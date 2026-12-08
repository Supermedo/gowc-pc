// SuperMedo God of War Collection PC - decompiled GOW1: small script-side pieces: the
// script variable tables' names and the Entity table's read, the anim-player starter's "done" slot, the
// script variables restored from a saved block, the named animation record lookups 0x2887c uses, the camera
// reset 0xb683c uses, the Mix template's "Test Instance" action and the brain base's destructors.
#include <cstring>

#include "gow1/engine/anim_swap.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/level_system.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"

extern "C" gowc::be<gowc::u32> g_hero_cam;   // hero_camera.cpp 0x53a1ac
extern "C" gowc::be<gowc::u32> g_0053b124;   // 1: a restore keeps the saved movies-seen list too (0x79310)

namespace gowc::game {

struct MusicPlayer;
MusicPlayer* music_player();                                  // behaviours.cpp 0x56085c
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix);   // behaviours.cpp 0xb86b4
void script_requests_clear();                                 // script_requests.cpp 0x1896c
u32 script_instance_remove(engine::Instance* in);             // script_spawn.cpp 0x20438
void hero_cam_reset(u8* cam, const char* name);               // hero_camera.cpp 0x53470
extern const void* const g_player_brain_base_vt;              // player.cpp: 0x4d2aa8

// the variable tables' names (0x34d8a0..) and entity_vars_read 0x187b8 moved to src/engine/game/script_entity_shared.cpp
// (GOW2 0x39b578.. / 0x17960)

// @gow1 0034dfb0 @gow2-open 0039bc64  the script entity lists as an anim player's starter (0x4d12d0 slot 0): the animation the
// script started is done, so the instance it played on (player +0x50 -> +0x14 -> +0x18) is removed
void entity_anim_done(void* /*owner*/, u8* player) {
    const u32 a = *ptr<be<u32>>(addr_of(player) + 0x50);
    const u32 b = *ptr<be<u32>>(a + 0x14);
    script_instance_remove(ptr<engine::Instance>(*ptr<be<u32>>(b + 0x18)));
}

// @gow1 0001c480  the script variables from a saved block (0x1c4 bytes from +8: countdowns, the movie, the
// movies seen, ...). The requests are dropped first; unless 0x53b124 is set the movies-seen list now in memory
// is kept over the saved one. A saved movie name is requested again (with more than ~3.1 MB free in the Levels
// heap at once, as movie_request does).
void script_variables_restore(const void* saved) {
    script_requests_clear();
    ScriptVariables& v = g_script_variables;
    u8* base = reinterpret_cast<u8*>(&v);
    u8 seen[0x190];
    u16 seen_count = 0;
    if (u32(g_0053b124) == 0) {
        seen_count = u16(v.movies_seen_count);
        std::memmove(seen, base + 0x3c, 0x190);   // @lib gow1 0031c5ec memmove
    }
    std::memmove(base + 8, saved, 0x1c4);
    if (u32(g_0053b124) == 0) {
        v.movies_seen_count = seen_count;
        std::memmove(base + 0x3c, seen, 0x190);
    }
    if (v.movie_name[0] == 0) return;
    ScriptEntityLists& l = g_script_entity_lists;
    mem::Heap* heap = g_level_system.levels_heap.get();
    l.movie_flags = addr_of(heap);
    if (s32(mem::heap_largest_free(heap, 8)) > 0x31e417) {
        l.movie_stage = 0u;
        l.movie_request = 1u;
    }
}

// @gow1 00019210  the first animation record (class 3) in the lists of the objects named `name` (the named
// entry and the ones chained after it at +8); null if none
u8* find_named_anim_record(const char* name) {
    for (u32 e = addr_of(engine::find_named(name)); e != 0; e = *ptr<be<u32>>(e + 8)) {
        const u32 head = *ptr<be<u32>>(e + 4);
        if (head == 0) continue;
        for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n)) {
            const u32 obj = *ptr<be<u32>>(n + 8);
            if (u16(*ptr<be<u16>>(obj + 2)) == 3) return ptr<u8>(obj);
        }
    }
    return nullptr;
}

namespace {

// an animation group's index (group +4 = its first index) of the animation whose name hash (entry +0x28,
// entries at group + word[0x30 + 4*i]) matches `name`; -1 if none
s32 group_anim_index(u8* group, const char* name) {
    const u32 g = addr_of(group);
    for (u32 i = 0; i < u32(*ptr<be<u32>>(g + 0xc)); i++) {
        const u32 off = *ptr<be<u32>>(g + 0x30 + 4 * i);
        // (the PS3 hashes the name again for each entry)
        if (s32(*ptr<be<s32>>(g + off + 0x28)) == s32(engine::name_hash(name, 0)))
            return s32(i + u32(*ptr<be<u32>>(g + 4)));
    }
    return -1;
}

}  // namespace

// @gow1 0001a77c  an animation's index in an animation record by name: first in the group named after
// obj's definition (obj +0x34 -> +0x38), then in every group of the record (count u16 +0x12, offsets from
// +0x18); -1 if none, or if record / name is null or the name empty
s32 anim_record_index_of(u8* record, const char* name, u8* obj) {
    if (record == nullptr || name == nullptr || name[0] == 0) return -1;
    if (obj != nullptr) {
        const u32 def = *ptr<be<u32>>(addr_of(obj) + 0x34);
        u8* group = engine::anim_record_find_group(record, engine::name_hash(ptr<char>(def + 0x38), 0));
        if (group != nullptr && u32(*ptr<be<u32>>(addr_of(group) + 0xc)) != 0) {
            const s32 i = group_anim_index(group, name);
            if (i >= 0) return i;
        }
    }
    const u32 r = addr_of(record);
    for (u32 k = 0; k < u16(*ptr<be<u16>>(r + 0x12)); k++) {
        u8* group = ptr<u8>(r + u32(*ptr<be<u32>>(r + 0x18 + 4 * k)));
        const s32 i = group_anim_index(group, name);
        if (i >= 0) return i;
    }
    return -1;
}

// @gow1 00053d18  the hero camera reset to the camera record named `name` (0x53470)
void hero_cam_reset_named(const char* name) { hero_cam_reset(ptr<u8>(u32(g_hero_cam)), name); }

// @gow1 000b8788  the Mix template's "Test Instance" action: the music player switches to that Mix (its index
// at +0x10) at once
void mix_test_instance(u8* tmpl) {
    music_player_set_mix(0.0f, music_player(), u16(*ptr<be<u16>>(addr_of(tmpl) + 0x10)));
}

// ---- the brain base (vtable 0x4d2aa8, player.cpp's k_brain_base_vt)

// @gow1 0036058c @gow2-twin 003a73e8
void brain_base_destruct(bep<const void>* self) { *self = g_player_brain_base_vt; }

// @gow1 0036055c  deleting
void brain_base_destroy(bep<const void>* self) {
    *self = g_player_brain_base_vt;
    mem::free_checked(self);
}

}  // namespace gowc::game

