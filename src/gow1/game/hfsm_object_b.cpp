// SuperMedo God of War Collection PC - decompiled GOW1: HFSM helpers next to
// hfsm_object.cpp that nothing in GOW1 calls: a named lookup, dropping the owner's message handlers, a class
// 26 node made for the owner, the owner's animation clips by name, and a clip played with the handlers
// moved onto its first evaluator.
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/game/actor.h"
#include "gow1/game/hfsm.h"

namespace gowc::engine {

namespace {
ObjClass* message_system() { return g_006cffd0[21]; }
u32 rd32(u32 a) { return *ptr<be<u32>>(a); }
// the owner's animation player: owner +0xfc -> +0x88
u32 owner_anim(Hfsm* h) { return rd32(rd32(addr_of(h->obj.owner.get()) + 0xfc) + 0x88); }
}  // namespace

// @gow1 0013a5b8  (the HFSM is not used)
void* hfsm_find_named(Hfsm*, const char* name) { return find_named(name); }

// @gow1 0013a5e4  the message handlers registered for the owner dropped
void hfsm_drop_handlers(Hfsm* h) { message_handlers_drop(message_system(), h->obj.owner.get()); }

// @gow1 0013a8cc  a class 26 node (c26_def_init(a, b, 1)) made, flagged 0x400, added to the owner's
// children and activated
Obj* hfsm_make_node(Hfsm* h, f32 a, f32 b) {
    C26Def def;
    c26_def_init(&def, a, b, 1);
    ObjClass* c = g_006cffd0[obj_class(def.id)];
    auto* o = static_cast<Obj*>(c->vt->create(c, &def));
    c26_obj_set_flags(o, 0x400);
    instance_add_child(h->obj.owner.get(), o);
    ObjClass* oc = obj_class_of(o);
    oc->vt->activate(oc, o);
    return o;
}

// @gow1 0013a9c0  the clip number (counted through all sets of the owner's animation definition) whose name
// hash matches `name`; -1 if none or no animation
s32 hfsm_clip_by_name(Hfsm* h, const char* name) {
    const u32 anim = owner_anim(h);
    if (anim == 0) return -1;
    const u32 def = rd32(anim + 0x1c);
    if (def == 0) return -1;
    const u32 sets = *ptr<be<u16>>(def + 0x12);
    if (sets == 0) return -1;
    s32 index = 0;
    for (u32 i = 0; i < sets; i++) {
        const u32 set = def + rd32(def + 0x18 + 4 * i);
        const u32 n = rd32(set + 0xc);
        for (u32 j = 0; j < n; j++) {
            const u32 off = rd32(set + 0x30 + 4 * j);
            if (s32(rd32(set + off + 0x28)) == s32(name_hash(name, 0))) return index;
            index++;
        }
    }
    return -1;
}

// @gow1 0013b424  clip `clip` started on the owner's animation (up to 0x20 evaluators, anim_play_clip(.., 1,
// 0)); the count is returned (0: negative clip or no animation). When none of the evaluators loops or holds
// (flags 0x108), the owner's message handlers move to the first evaluator there is.
s32 hfsm_play_clip(Hfsm* h, s32 clip) {
    if (clip < 0) return 0;
    const u32 anim = owner_anim(h);
    if (anim == 0) return 0;
    bep<Obj> evals[0x20];
    const s32 n = s32(anim_play_clip(ptr<Obj>(anim), u32(clip), evals, 0x20, 1, 0));
    if (n <= 0) return n;
    for (s32 i = 0; i < n; i++) {
        const u32 e = addr_of(evals[i].get());
        if (e != 0 && (rd32(e + 0x30) & 0x108) != 0) return n;
    }
    s32 first = -1;
    for (s32 i = 0; i < n; i++) {
        if (evals[i]) {
            first = i;
            break;
        }
    }
    if (first < 0) return n;
    hfsm_drop_handlers(h);
    hfsm_handler_add(h, reinterpret_cast<u8*>(evals[first].get()));
    return n;
}

}  // namespace gowc::engine
