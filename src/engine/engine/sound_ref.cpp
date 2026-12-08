// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: sound handles and references
// (moved from src/gow1/engine/level_sets.cpp).
#include "engine/engine/sound_ref.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/sound/sound_init.h"

namespace gowc::engine {

// @gow1 001b2754 @gow2 002a6500  a SCREAM handle still names its voice (0: yes, -1: no)
bool sound_handle_alive(const be<u32>* handle) {
    const u32 h = *handle;
    if (h == 0) return true;
    if (h == 0xffffffffu) return false;
    const u32 slot = h >> 28;
    const u32 serial = (h >> 16) & 0xfff;
    const u8* table = sound::g_smpd_shared.state_ptr.get();   // 0x698a00: SMPD's mirrored state
    const u32 cur = u32(*reinterpret_cast<const be<u32>*>(table + slot * 36 + 0x110 + 4)) >> 20;
    return serial == cur;
}

// @gow1 001b2804 @gow2 002a662c
bool sound_is_ref(const SoundRef* s) { return obj_type(u32(s->id)) == 2; }   // (external: sound_ref_b.cpp)

// @gow1 001b328c @gow2 002a689c  a sound reference finds its sound (a type-1 frame of that hash in a level of the world's
// default level), keeping it while its handle lives; false: none
bool sound_ref_resolve(SoundRef* s) {   // (external: sound_ref_b.cpp)
    if (s->target.get()) {
        if (sound_handle_alive(&s->handle)) return true;
        s->target = nullptr;
        s->handle = 0;
    }
    // the world's default level (re-read for every step, as the PS3 does)
    auto worlds = [] {
        LevelSet* w = lset(world_class());
        return reinterpret_cast<LevelClass*>(sub_at(w, w->base_slot));
    };
    for (ObjClass* l = level_class_first(worlds()); l; l = level_class_next(worlds())) {
        const u32 f = frame_find_hash(ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x4c))),
                                      u32(s->hash));
        auto* found = ptr<SoundRef>(f);
        if (found && obj_type(u32(found->id)) == 1) {
            s->target = found;
            s->handle = u32(found->handle);
            return true;
        }
    }
    return false;
}

// @gow1 001b34fc @gow2 002a6a84  (moved from src/gow1/engine/level_sets.cpp) the sound loops (its handle's bit 4); a
// reference is resolved first
bool sound_loops(const ObjDef* sound) {
    auto* s = const_cast<SoundRef*>(reinterpret_cast<const SoundRef*>(sound));
    if (sound_is_ref(s)) sound_ref_resolve(s);
    return (u32(s->handle) >> 4) & 1;
}

}  // namespace gowc::engine
