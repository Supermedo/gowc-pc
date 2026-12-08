// SuperMedo God of War Collection PC - decompiled GOW1: the run callbacks of the class-4 script object types
// ("SCR_..." registered by game_init, 0x353e7c-0x35a6xx). Each type's first run makes its state (the
// object's +0x4c), sets the release callback and, once the object is active and its owner shown, switches
// `run` to the type's per-frame function.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::rope {
void shadow_at_joint(void* state, u8* o);   // bar_soldier.cpp 0x80534
void parts_reset_pose_hide(void*, u8* o);    // 0x80a00
void anim_random_clip(be<u32>* st, u8* o);   // 0x8065c
void anim_random_clip_reset(be<u32>* st, u8* o);   // 0x80980
}

namespace gowc::game {

using engine::C4Obj;

namespace {
// the common test of the first runs: the object is active (state bit 2) and its owner not hidden (bit 0)
bool c4_runs(C4Obj* o) {
    if (!(u16(o->state) & 4)) return false;
    engine::Instance* owner = o->owner.get();
    return !owner || !(u16(owner->state) & 1);
}
}  // namespace

// ---- SCR_Shadow: the instance's shadow under one of its joints (the state is one unused byte)

namespace {
// @gow1 00357e84
void scr_shadow_release(C4Obj* o) {
    if (o->type_state) mem::free_checked(o->type_state.get());
    o->type_state = nullptr;
}
// @gow1 00357ecc
void scr_shadow_run(C4Obj* o) { rope::shadow_at_joint(o->type_state.get(), reinterpret_cast<u8*>(o)); }
}  // namespace

// @gow1 00357ed8
void scr_shadow_first_run(C4Obj* o) {
    if (!o->type_state) o->type_state = mem::alloc(1);
    o->release = scr_shadow_release;
    if (!c4_runs(o)) return;
    o->run = scr_shadow_run;
    if (s16(o->delay) < 0) return;
    rope::shadow_at_joint(o->type_state.get(), reinterpret_cast<u8*>(o));
}

// ---- SCR_Sky: the sky model, its parts put back in their bind pose and the object hidden (bits 0 and 1);
// nothing per frame (the state is one unused byte)

namespace {
// @gow1 00358090  @gow1 00358054 @gow1 003605b8 (SCR_AresSky's, the same)
void scr_state_free(C4Obj* o) {
    mem::free_checked(o->type_state.get());
    o->type_state = nullptr;
}
// @gow1 00357f9c
void scr_sky_run(C4Obj*) {}
}  // namespace

// @gow1 00357fac
void scr_sky_first_run(C4Obj* o) {
    if (!o->type_state) {
        void* st = mem::alloc(1);
        rope::parts_reset_pose_hide(st, reinterpret_cast<u8*>(o));
        o->type_state = st;
    }
    o->release = scr_state_free;
    if (!c4_runs(o)) return;
    o->run = scr_sky_run;
}

// ---- SCR_AresSky: the sky playing a random clip of its animation (the state is two words)

namespace {
// @gow1 00357fa0
void scr_ares_sky_run(C4Obj* o) {
    rope::anim_random_clip(static_cast<be<u32>*>(o->type_state.get()), reinterpret_cast<u8*>(o));
}
}  // namespace

// @gow1 003580cc
void scr_ares_sky_first_run(C4Obj* o) {
    if (!o->type_state) {
        auto* st = static_cast<be<u32>*>(mem::alloc(8));
        rope::anim_random_clip_reset(st, reinterpret_cast<u8*>(o));
        o->type_state = st;
    }
    o->release = scr_state_free;
    if (!c4_runs(o)) return;
    o->run = scr_ares_sky_run;
    if (s16(o->delay) < 0) return;
    scr_ares_sky_run(o);
}

}  // namespace gowc::game
