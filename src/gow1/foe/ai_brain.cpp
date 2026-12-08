// SuperMedo God of War Collection PC - decompiled GOW1: an AI creature's brain once it is dead (see
// foe/ai_brain.h). The brain's fields as this file reads them (A's AiBrainView in game/player.cpp):
//   +0x08 u64  the creature's state (+0x160) at the last frame
//   +0x10 u64  the creature's flags (+0x2c0) at the last frame
//   +0x18 f32  time since death (slot 4 sets 0)
//   +0x1c u32  1: fx time reached (class 39 off), 2: the death effect found the body's bones
//   +0x20      the death effect definition (template +0x254 by name; 0: none)
//   +0x24 f32  fx_time: when the darkening ends and the fade / effect start (template +0x24c)
//   +0x28 f32  fx_len: how long the fade takes (template +0x250)
#include <cmath>
#include <cstdio>

#include "gow1/foe/ai_brain.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;           // the object handle table
extern gowc::be<gowc::f32> g_0052b750;       // the frame's scaled step
extern gowc::be<gowc::u32> g_00539c60;       // the material's "SheetFX" offset (actor.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;   // the MFX template (game_templates.cpp)
}

namespace gowc::game {
void frame_register_current(const char* name, void* value);   // 0x1bd904 game_start.cpp
}
namespace gowc::engine {
void actor_set_alpha(Actor* a, f32 alpha);                     // 0x607b8 actor.cpp
}

namespace gowc::foe {

using engine::Actor;
using engine::DList;
using engine::Instance;
using engine::ObjClass;
using engine::ObjHdr;
using engine::Vec4;

namespace {

struct BrainView {
    u8 _00[8];
    be<u64> last_state;   // 0x08
    be<u64> last_flags;   // 0x10
    be<f32> time;         // 0x18
    be<u32> flags;        // 0x1c
    bep<void> fx;         // 0x20
    be<f32> fx_time;      // 0x24
    be<f32> fx_len;       // 0x28
};
static_assert(offsetof(BrainView, fx_len) == 0x28);

BrainView* view(game::PlayerBrain* b) { return reinterpret_cast<BrainView*>(b); }

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<u8>(u32(fld<be<u32>>(e, 8)));
}

// every instance hanging under `root` (its scene list), depth first, as the PS3's 16-deep stack walks them
template <class F>
void each_child_instance(Instance* root, F f) {
    struct Level {
        DList* head;
        DList* cur;
    } stack[16];
    auto* list = static_cast<DList*>(root->scene_list.get());
    if (!list || list->next.get() == list) return;
    s32 depth = 0;
    stack[0] = {list, list->next.get()};
    while (depth >= 0) {
        auto* in = static_cast<Instance*>(stack[depth].cur->value.get());
        f(in);
        auto* sub = static_cast<DList*>(in->scene_list.get());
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

// a level object's frame entered (its manager's slot 0x40; the ObjHdr is at +4 of the C++ object)
void level_enter(u8* level) {
    auto* hdr = reinterpret_cast<ObjHdr*>(level + 4);
    ObjClass* c = engine::obj_class_of(hdr);
    c->vt->slot_40(c, hdr);
}

}  // namespace

// instance_tint_models (@gow1 0005f854 @gow2-twin 000621c0): moved to src/engine/foe/instance_tint.cpp

// @gow1 000621a4  the actor's instance and all its child instances: class 39 deactivated
void actor_deactivate_c39_tree(Actor* a) {
    engine::instance_deactivate_class(a->instance.get(), 39);
    each_child_instance(a->instance.get(), [](Instance* in) { engine::instance_deactivate_class(in, 39); });
}

// @gow1 00062514  the actor's instance and all its child instances tinted
void actor_tint_tree(Actor* a, Vec4 tint) {
    instance_tint_models(a->instance.get(), tint);
    each_child_instance(a->instance.get(), [&](Instance* in) { instance_tint_models(in, tint); });
}

// @gow1 000d4b44  time goes on at the creature's speed (slot 25 eased into 0.75..1, times +0x158); until
// `start` the models darken from white to black, then the instance tree fades out over `len`. The class 30
// objects of kind 10 or below are hidden (+0xb4 = 0) each frame. 1 once the fade is over.
u32 ai_brain_fade(f32 start, f32 len, game::PlayerBrain* pb, rope::Creature* c) {
    BrainView* b = view(pb);
    const f32 step = g_0052b750;
    const f32 was = b->time;
    const f32 speed = std::fmaf(engine::vcall<f32>(c, 25), 0.25f, 0.75f) * f32(c->_158);
    const f32 t = std::fmaf(step, speed, was);
    b->time = t;
    const f32 end = start + len;
    if (!(t > start)) {
        const f32 k = 1.0f - t / start;
        actor_tint_tree(c, Vec4{k, k, k, 1.0f});
    } else if (end < t || end == t) {
        engine::actor_set_alpha(c, 0.0f);
    } else {
        engine::actor_set_alpha(c, 1.0f - (t - start) / len);
    }
    for (void* link = c->instance->children[engine::child_slot(30)].get(); link;
         link = *static_cast<bep<void>*>(link)) {
        u8* o = static_cast<u8*>(link) - 0x1c;   // (0 for link 0x14 in the original: never)
        if (((u32(fld<be<u32>>(o, 8)) >> 16) & 0xfff) <= 10) fld<be<u32>>(o, 0xb4) = 0;
    }
    return f32(b->time) > end ? 1 : 0;
}

// @gow1 000d49bc  the death effect ended: no more target; its instance taken off the body; the object of the
// body's first live handle (+0xf4 list) gets bits 0..1 of its slot-16 object's +0x1c cleared
void ai_brain_fx_end(orb::AnimEffectHandle* e) {
    Instance* in = e->instance.get();
    Instance* owner = in->owner.get();
    u32 h = 0;
    if (auto* list = static_cast<DList*>(owner->_f4.get())) {
        for (DList* n = list->next.get(); n != list; n = n->next.get()) {
            if ((addr_of(n->value.get()) & 0xe0000000u) == 0) {
                h = addr_of(n->value.get());
                break;
            }
        }
    }
    u8* obj = handle_obj(h);
    orb::effect_set_target(e, nullptr);
    engine::instance_detach(owner, in);
    if (!obj) return;
    if (u8* r = engine::vcall<u8*>(obj, 16)) fld<be<u32>>(r, 0x1c) = u32(fld<be<u32>>(r, 0x1c)) & ~3u;
}

// @gow1 000d7664  slot 5: one frame of a dead creature. Returns 1 once the fade is over, unless the death
// effect found the body's bones (then it keeps the body; 0 until the fade is over).
u32 ai_brain_frame(game::PlayerBrain* pb, rope::Creature* c) {
    BrainView* b = view(pb);
    const u32 flags_now = c->flags;
    const u32 state_now = c->state;
    const u32 done = ai_brain_fade(b->fx_time, b->fx_len, pb, c);
    if (!(u32(b->flags) & 1) && f32(b->time) >= f32(b->fx_time)) {
        b->flags = u32(b->flags) | 1;
        actor_deactivate_c39_tree(c);
        if (b->fx) {
            Instance* in = c->instance.get();
            ObjClass* inst_class = g_006cffd0[engine::kClassInstance].get();
            u8* level = static_cast<u8*>(inst_class->vt->slot_50(inst_class, in));
            level_enter(fld<bep<u8>>(level, 0x88).get());
            level = static_cast<u8*>(inst_class->vt->slot_50(inst_class, in));
            level_enter(level);
            orb::AnimEffectHandle* e = orb::anim_effect_handle_alloc();
            engine::Mat4 identity{};
            for (s32 i = 0; i < 16; i += 5) identity.m[i] = 1.0f;
            orb::anim_effect_construct_def(e, b->fx.get(), identity, in, engine::kJointOwner);
            if (s32(u32(e->flags)) >= 0) {
                char name[0x60];
                std::sprintf(name, "%s_BD", reinterpret_cast<const char*>(fld<bep<u8>>(in, 0x1c).get() + 0xc));
                void* bones = engine::find_named(name);
                if (!bones) {
                    bones = mem::alloc(0xa0);
                    orb::model_bone_weights(in->model.get(), static_cast<orb::BoneWeights*>(bones));
                    game::frame_register_current(name, bones);
                }
                b->flags = u32(b->flags) | 2;
                orb::effect_set_target(e, bones);
                e->on_end = ai_brain_fx_end;
            }
            inst_class->vt->slot_44(inst_class);
            ObjClass* world = g_006cffd0[27].get();
            world->vt->slot_44(world);
        }
    }
    b->last_state = state_now;
    b->last_flags = flags_now;
    return done ? ((u32(b->flags) ^ 2) >> 1) & 1 : 0;
}

// ---- the hero's brain (vtable 0x4d2a88, game/player.cpp; one 0x40-byte slot): the same fade, with its times
// at +0x28 / +0x2c

// @gow1 000d4fbc  slot 5: one frame of the dead hero (the fade only); the state / flags kept as for the AI
u32 player_brain_frame(game::PlayerBrain* pb, rope::Creature* c) {
    BrainView* b = view(pb);
    const u32 state_now = c->state;
    const u32 flags_now = c->flags;
    const u32 done = ai_brain_fade(fld<be<f32>>(pb, 0x28), fld<be<f32>>(pb, 0x2c), pb, c);
    b->last_flags = flags_now;
    b->last_state = state_now;
    return done;
}

// @gow1 000d5018  the hero's hurt glow: the first model part's material (+0x108; with its +0x20 >= 0) gets
// +0x11c = 1 - the creature's slot 25 value; else 0. (The brain is not used.)
void player_brain_hurt_glow(game::PlayerBrain*, rope::Creature* c) {
    u8* part = nullptr;
    if (void* link = c->instance->children[engine::child_slot(15)].get()) part = static_cast<u8*>(link) - 0x14;
    u8* mat = fld<bep<u8>>(part, 0x108).get();
    if (mat && s32(u32(fld<be<u32>>(mat, 0x20))) >= 0) {
        fld<be<f32>>(part, 0x11c) = 1.0f - engine::vcall<f32>(c, 25);
        return;
    }
    fld<be<f32>>(part, 0x11c) = 0.0f;
}

// @gow1 000d5168  the hero lands on a ledge: the ground material's (+0x228) MFX entry plays at the hero's x / z
// and ground height (+0x21c), facing up, in the ground's set (+0x234). (The brain is not used.)
void player_brain_land(game::PlayerBrain*, rope::Creature* c) {
    const u32 mat = fld<be<u32>>(c, 0x228);
    if (!mat) return;
    const s32 ref = *ptr<be<s32>>(mat + u32(g_00539c60));
    auto* entry = reinterpret_cast<u8*>(vfs::template_instance(g_0053b180.get(), u16(ref), true));
    Vec4 pos;
    pos.x = fld<be<f32>>(c, 0x78);
    pos.y = fld<be<f32>>(c, 0x21c);
    pos.z = fld<be<f32>>(c, 0x80);
    pos.w = fld<be<f32>>(c, 0x84);
    Vec4 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    up.w = 0.0f;
    creature_land_fx(entry, c, ptr<ObjClass>(u32(fld<be<u32>>(c, 0x234))), pos, up);
}

}  // namespace gowc::foe
