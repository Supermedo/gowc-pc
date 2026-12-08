// SuperMedo God of War Collection PC - decompiled GOW1: the "SavePoint" behaviour: its
// create (0xe0a2c, the type's slot 2), its enter (0xe08f4) and the one state's handler (0x369734).
// A save point is an instance whose model part (class 15) has a class 8 object with marker +0x34 == 0; then the
// part's colours are reset and it is flagged 0x1000 in +0xc0 (cleared in +0xc8); while the hero
// is near, each message 100 offers the save point to him (the nearest offer wins, player_stats_b.cpp).
#include "gow1/core/behavior_types.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/player_aim_b.h"
#include "gow1/mem/heap.h"

extern gowc::be<gowc::u32> g_player_obj;   // 0x53ad38 the player object (player.cpp)

namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);       // 0xe0804 (a copy of 0xe052c, push_pull.cpp)
void behaviour_destruct_copy(Behaviour* b);  // 0x36984c twins_b.cpp
}
namespace gowc::foe {
// the shared child-state exit (foe/enemy1.cpp; 0x369664 is one of its copies)
void enemy1_child_exit(engine::HfsmState* self, engine::HfsmState* next, engine::Hfsm* h, engine::HfsmMsg* msg);
}
namespace gowc::game {
void behaviour_base_destroy(engine::Behaviour* b);   // 0x369888 behaviour_types_b.cpp
}

namespace gowc::game {

using engine::Behaviour;
using engine::BehaviourVt;
using engine::Hfsm;
using engine::HfsmChildState;
using engine::HfsmMsg;
using engine::HfsmState;
using engine::HfsmStateVt;
using engine::Instance;

// the SavePoint behaviour (0x1c bytes, heap_alloc 0x10-aligned)
struct SavePoint : Behaviour {
    bep<Instance> actor;          // 0x04 the hfsm's owner
    be<u32> data;                 // 0x08 the definition's data word (the offer id)
    bep<u8> part;                 // 0x0c the model part's class 8 object with marker 0 (0: none found)
    HfsmState root;               // 0x10 vt 0x4d3378
    HfsmChildState idle;          // 0x14 vt 0x4d3388, parent = root
};
GOWC_SIZE(SavePoint, 0x1c);

namespace {

constexpr u16 kMsgOffer = 100;

// the root state: takes nothing (0x36965c, the shared "return 0" of tu_000b71f8_no_pool_a in behaviours.cpp)
HfsmState* save_point_root_handle(HfsmState*, Hfsm*, HfsmMsg*) { return nullptr; }
// ... and leaves quietly (0x369658, one of the shared empty functions)
void save_point_root_exit(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

// @gow1 00369734  the idle state: message 100 offers the save point (its world position) to the hero; every
// other message goes to the root state
HfsmState* save_point_idle_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* sp = static_cast<SavePoint*>(h->behaviour.get());
    if (u16(msg->type) != kMsgOffer) {
        HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
        return parent->vt->handle(parent, h, msg);
    }
    Instance* in = sp->actor.get();
    const u32 player = u32(g_player_obj);
    const u32 id = u32(sp->data);
    const engine::Mat4* m = &in->local;
    if (s16(in->joint) != engine::kJointNone) {
        if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
        m = &in->world;
    }
    engine::Vec4 at;
    at.x = f32(m->m[12]);
    at.y = f32(m->m[13]);
    at.z = f32(m->m[14]);
    at.w = f32(m->m[15]);
    player_offer_nearest(reinterpret_cast<PlayerCtl*>(uintptr_t(player)), id, at, u32(addr_of(sp->part.get())));
    return nullptr;
}

const HfsmStateVt k_save_point_root_vt = {save_point_root_handle, save_point_root_exit};   // @gow1 004d3378
const HfsmStateVt k_save_point_idle_vt = {save_point_idle_handle, foe::enemy1_child_exit};  // @gow1 004d3388

// @gow1 000e08f4  enter: keeps the actor and the data word, marks the actor (+0xf8 -1, +0xec bit 0x40000), finds
// the class 8 object of the actor's first model part whose +0x34 is 0 (the last such wins) and lights the part
HfsmState* save_point_enter(Behaviour* b, Hfsm* h, HfsmMsg*) {
    auto* sp = static_cast<SavePoint*>(b);
    Instance* in = reinterpret_cast<Instance*>(h->obj.owner.get());
    const u32 data = *reinterpret_cast<const be<u32>*>(engine::push_pull_data(h));
    sp->actor = in;
    sp->data = data;
    in->_f8 = -1;
    auto* flags = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0xec);
    *flags = u32(*flags) | 0x40000;
    sp->part = nullptr;
    void* link = sp->actor->children[engine::child_slot(15)].get();
    // NB: the PS3 reads the class 8 list without checking that the actor has a model part (class 15)
    auto* model = link ? reinterpret_cast<engine::C13Part*>(engine::obj_from_link(link)) : nullptr;
    const s32 n = s32(u32(static_cast<engine::HeapArray*>(model->class8.get())->count));
    if (n > 0) {
        for (s32 i = 0; i < n; ++i) {
            auto* arr = reinterpret_cast<bep<u8>*>(static_cast<engine::HeapArray*>(model->class8.get())->data.get());
            u8* o = arr[i].get();
            if (f32(*reinterpret_cast<const be<f32>*>(o + 0x34)) == 0.0f) sp->part = o;
        }
        if (sp->part) {
            engine::c13_part_reset_colours(model);
            model->bits_c0 = u64(model->bits_c0) | 0x1000;
            model->bits_c8 = u64(model->bits_c8) & ~u64(0x1000);
        }
    }
    return &sp->idle;
}

const BehaviourVt k_save_point_vt = {engine::behaviour_destruct_copy, behaviour_base_destroy,
                                     save_point_enter};   // @gow1 004d3340

}  // namespace

// @gow1 000e0a2c  SavePoint's behaviour-type create slot
void* save_point_create(behavior::BehaviorType*) {
    auto* sp = static_cast<SavePoint*>(mem::heap_alloc(mem::heap_current(), sizeof(SavePoint), 0x10));
    sp->root.vt = &k_save_point_root_vt;
    sp->vt = &k_save_point_vt;
    sp->idle.parent = &sp->root;
    sp->idle.vt = &k_save_point_idle_vt;
    return sp;
}

}  // namespace gowc::game
