// SuperMedo God of War Collection PC - decompiled GOW2: the "SavePoint" behaviour: its create
// (0xfb4f8, the type's slot 0), its enter (0xfb574) and the idle state's handler (0x3b40cc). GOW1's twin is
// src/gow1/game/save_point_b.cpp; GOW2 takes the behaviour from the type's pool (0xfb4a8) instead of the heap.
// A save point is an instance whose model part (class 15) has a class 8 object with marker +0x34 == 0; the part's
// colours are reset and it is flagged 0x1000 in +0xc0 (cleared in +0xc8); each message 100 offers it to the hero.
#include "gow1/core/behavior_types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/player_aim_b.h"

extern "C" {
extern gowc::be<gowc::u32> g_007eec74[];   // the child-list slot of each class
extern gowc::be<gowc::u32> g_00577968;     // the player
void behaviour_base_destruct2(gowc::engine::Behaviour* b);   // 0x3b41f4 (vslots_hi2.cpp)
}

namespace gowc::engine {
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);   // 0xfb364 (src/engine/game/listener_base.cpp)
}
namespace gowc::foe {
void enemy1_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);   // 0x3b4060
}
namespace gowc::game {
void* pool_fb4a8_b173(const u8* level);   // 0xfb4a8 (pools_b173.cpp)
void behaviour_dtor_fb444_c6(u8* b);      // 0x3b40bc (vslots_c6.cpp)
void c13_part_reset_colours2(u8* p);      // 0x27c540 (breakable2.cpp)
}

namespace gowc::game {

using engine::Behaviour;
using engine::BehaviourVt;
using engine::Hfsm;
using engine::HfsmChildState;
using engine::HfsmMsg;
using engine::HfsmState;
using engine::HfsmStateVt;

namespace {

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// the root state: takes nothing (0x3b4058, a shared "return 0") and leaves quietly (0x3b4054, a shared nop)
HfsmState* save_point_root_handle2(HfsmState*, Hfsm*, HfsmMsg*) { return nullptr; }
void save_point_root_exit2(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

// @gow2 003b40cc  the idle state: message 100 offers the save point (the actor's world position) to the hero with
// its id (+8) and part (+0xc); every other message goes to the parent state
HfsmState* save_point_idle_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* sp = p8(w(h, 0x2c));
    if (u16(msg->type) != 100) {
        HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
        return parent->vt->handle(parent, h, msg);
    }
    const u32 player = g_00577968;
    if (!player) return nullptr;
    u8* in = p8(w(sp, 4));
    const u32 id = w(sp, 8);
    const u8* m = in + 0x20;
    if (s16(u16(at<be<u16>>(in, 0x60))) != -1) {
        if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::Instance*>(in), engine::g_xform_stamp);
        m = in + 0x70;
    }
    const engine::Vec4 pos{at<be<f32>>(const_cast<u8*>(m), 0x30), at<be<f32>>(const_cast<u8*>(m), 0x34),
                           at<be<f32>>(const_cast<u8*>(m), 0x38), at<be<f32>>(const_cast<u8*>(m), 0x3c)};
    player_offer_nearest(reinterpret_cast<PlayerCtl*>(uintptr_t(player)), id, pos, u32(w(sp, 0xc)));
    return nullptr;
}

const HfsmStateVt k_save_point_root_vt2 = {save_point_root_handle2, save_point_root_exit2};    // 0x512a20
const HfsmStateVt k_save_point_idle_vt2 = {save_point_idle_handle2, foe::enemy1_child_exit};   // 0x512a30

// @gow2 000fb574  enter: keeps the actor (the hfsm's owner +0x1c) and the data word, marks the actor (+0xf8 -1,
// +0xec bit 0x40000), finds the class 8 object of the actor's first model part whose +0x34 is 0 (the last such
// wins) and lights the part; the idle state
HfsmState* save_point_enter2(Behaviour* b, Hfsm* h, HfsmMsg*) {
    u8* sp = reinterpret_cast<u8*>(b);
    u8* in = p8(w(h, 0x1c));
    const u32 data = *reinterpret_cast<const be<u32>*>(engine::push_pull_data(h));
    w(sp, 4) = addr_of(in);
    w(sp, 8) = data;
    w(in, 0xf8) = 0xffffffffu;
    w(in, 0xec) = u32(w(in, 0xec)) | 0x40000u;
    w(sp, 0xc) = 0u;
    // NB: the PS3 reads the class 8 list without checking that the actor has a model part (class 15)
    const u32 link = w(p8(w(sp, 4)), 0xb8 + u32(g_007eec74[15]) * 4);
    u8* model = link ? p8(link - 0x14) : nullptr;
    const s32 n = s32(u32(w(p8(w(model, 0xd0)), 4)));
    if (n > 0) {
        for (s32 i = 0; i < n; ++i) {
            const u32 o = w(p8(u32(w(p8(w(model, 0xd0)), 8)) + u32(i) * 4), 0);
            if (f32(at<be<f32>>(p8(o), 0x34)) == 0.0f) w(sp, 0xc) = o;
        }
        if (u32(w(sp, 0xc)) != 0) {
            c13_part_reset_colours2(model);
            at<be<u64>>(model, 0xc0) = u64(at<be<u64>>(model, 0xc0)) | 0x1000u;
            at<be<u64>>(model, 0xc8) = u64(at<be<u64>>(model, 0xc8)) & ~u64(0x1000u);
        }
    }
    return reinterpret_cast<HfsmState*>(sp + 0x14);
}

void save_point_destroy2(Behaviour* b) { behaviour_dtor_fb444_c6(reinterpret_cast<u8*>(b)); }

const BehaviourVt k_save_point_vt2 = {behaviour_base_destruct2, save_point_destroy2, save_point_enter2};   // 0x5129e8

}  // namespace

// @gow2 000fb4f8  SavePoint's behaviour-type create slot: one from the type's pool of the level's heap (class
// 0x16's slot 0x48); +0x10 the root state, +0x14 the idle state (parent: the root)
void* save_point_create2(behavior::BehaviorType*) {
    engine::ObjClass* wc = engine::obj_class_by_index(0x16);
    u8* sp = static_cast<u8*>(pool_fb4a8_b173(ptr<u8>(wc->vt->slot_48(wc))));
    auto* root = reinterpret_cast<HfsmState*>(sp + 0x10);
    auto* idle = reinterpret_cast<HfsmChildState*>(sp + 0x14);
    root->vt = &k_save_point_root_vt2;
    reinterpret_cast<Behaviour*>(sp)->vt = &k_save_point_vt2;
    idle->parent = root;
    idle->vt = &k_save_point_idle_vt2;
    return sp;
}

}  // namespace gowc::game
