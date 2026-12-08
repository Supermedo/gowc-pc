// SuperMedo God of War Collection PC - decompiled GOW1: small actor helpers the creature code uses (// foe/actor_util.cpp). The actor classes themselves are A's game/actor.h; these are the PS3's 0x5f990..0x62440
// and 0x470f0 / 0x47674 helpers that only the creature (rope/, foe/) code reaches.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/instance.h"

namespace gowc::engine { struct Actor; struct PhysActor; struct HandleTable; }
namespace gowc::game { struct CreatureAura; }

namespace gowc::foe {

// every instance hanging under `root` (its scene list, Instance +0xb4), depth first, as the PS3's 16-deep
// stack walks them
template <class F>
void each_child_instance(engine::Instance* root, F f) {
    struct Level {
        engine::DList* head;
        engine::DList* cur;
    } stack[16];
    auto* list = static_cast<engine::DList*>(root->scene_list.get());
    if (!list || list->next.get() == list) return;
    s32 depth = 0;
    stack[0] = {list, list->next.get()};
    while (depth >= 0) {
        auto* in = static_cast<engine::Instance*>(stack[depth].cur->value.get());
        f(in);
        auto* sub = static_cast<engine::DList*>(in->scene_list.get());
        if (sub && sub->next.get() != sub) {
            ++depth;
            stack[depth] = {sub, sub->next.get()};
            continue;
        }
        stack[depth].cur = stack[depth].cur->next.get();
        while (stack[depth].head == stack[depth].cur) {
            if (--depth < 0) break;
            stack[depth].cur = stack[depth].cur->next.get();
        }
    }
}

// the actor's combat control (slot 12) +0x1ac bits: 0x400 / 0x1000 set or cleared (no control: nothing)
void actor_ctl_set_400(engine::Actor* a);      // 0x5f990
void actor_ctl_clear_400(engine::Actor* a);    // 0x5fa1c
void actor_ctl_set_1000(engine::Actor* a);     // 0x605c8
void actor_ctl_clear_1000(engine::Actor* a);   // 0x60654

void instance_sleep(engine::Instance* in);          // 0x5fce0 classes 39 / 17 / 3 off, class 30 kinds <= 10 held
void actor_sleep_tree(engine::Actor* a);            // 0x61994 auras hidden, the whole instance tree asleep
void actor_deactivate_c17_tree(engine::Actor* a);   // 0x61e34
void actor_activate_c17_tree(engine::Actor* a);     // 0x61fec
void actor_activate_c39_tree(engine::Actor* a);     // 0x6235c

void handle_release(engine::HandleTable* t, u32 handle);   // 0x664b4 the entry freed, off its instance's ring
void actor_release_handle(engine::Actor* a);              // 0x5ff74 the instance's first actor handle released

u32 actor_hurt(engine::Actor* a, f32 amount);             // 0x613a4 (slot 8) 1: a minigame threshold was crossed
engine::Vec4* actor_aim_point(engine::Vec4* out, engine::Actor* a, u32 raised);   // 0x601bc (slot 29)
void actor_set_stun(engine::Actor* a, f32 t);             // 0x6057c +0x16c (and the hit-stun state bit)
void actor_play_sound_named(engine::Actor* a, const char* name);   // 0x60098
void actor_stop_sound(engine::Actor* a, u32 hash);        // 0x600d8
void actor_stop_sound_named(engine::Actor* a, const char* name);   // 0x60150
engine::Vec4* vel_drag(f32 drag, f32 step, engine::Vec4* out, engine::Vec4 v);   // 0x606e4

void actor_place_smooth(f32 lift, engine::Actor* a, engine::Vec4 p, engine::Mat4 X);   // 0x62734 actor_xform.cpp

f32 snap_min_size(f32 v, f32 limit);                      // 0x470f0 0 near 0, else at least `limit` in size
void phys_actor_follow_joint(engine::PhysActor* a);       // 0x47674 the attach joint's matrix into +0x1ac

// creature_weapon.cpp: the aura's weapon (an Attachment template entry) and its frame
void aura_set_weapon(game::CreatureAura* aura, s32 id);   // 0xbea30
void aura_frame(game::CreatureAura* aura);                // 0xbd6ec
void blades_rewind(u8* effect);                            // 0xc33ec the blades' effect started over
void blades_look_chaos(u8* effect);                        // 0xc33c4
void blades_look_god(u8* effect);                          // 0xc33d8
void weapon_slot_spark(u8* slot, u8* owner, s32 id, engine::Vec4 pos, engine::Vec4 dir, engine::ObjClass* set);   // 0xbeee8

}  // namespace gowc::foe
