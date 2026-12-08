// SuperMedo God of War Collection PC - decompiled GOW2: GOW2 build copies of small GOW1 engine
// functions whose GOW2 code is the same ("closed" pairs) but whose GOW1 files the gow2 target does not compile. The
// ones gow2 code calls by their GOW1 names keep those names (they were fatal link stubs); the others get a 2.
#include <cmath>
#include <utility>

#include "gowc/types.h"
#include "gow1/engine/flash_player.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"

namespace gowc::engine {

namespace {
u32 w32(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
}  // namespace

// @gow2 002a3648  (GOW1 c26_obj_paused 0x1aeaec, level_sets.cpp) 1: the object's sounds are paused (its pause count
// +0xcf above 0). Called by music2.cpp
u8 c26_obj_paused(C26Obj* o) { return s8(reinterpret_cast<const u8*>(o)[0xcf]) > 0 ? 1 : 0; }

// @gow2 00252be0  (GOW1 instance_level_find 0x15d7ac, world_class.cpp) the instance level of a default level made in
// this world level with this key (its definition's +0x4c): the level class's active list (+0x24, links 0xc into each
// level; the link 8 is no level) searched for parent +0x88 and key +0x98. Called by scr_entities2.cpp
InstanceLevel* instance_level_find(LevelClass* l, ObjClass* world, u32 key) {
    for (u32 link = w32(l, 0x24); link != 0; link = w32(ptr<u8>(link), 0)) {
        u8* il = link == 8 ? nullptr : ptr<u8>(link - 0xc);
        if (w32(il, 0x88) == addr_of(world) && w32(il, 0x98) == key) return reinterpret_cast<InstanceLevel*>(il);
    }
    return nullptr;
}

// @gow2 00252108  (GOW1 instance_level_words 0x15d4f0, instance_level_b.cpp) +0x9c, and +0xa0 into *second (when
// given)
u32 instance_level_words2(InstanceLevel* l, be<u32>* second) {
    if (second != nullptr) *second = w32(l, 0xa0);
    return w32(l, 0x9c);
}

// @gow2 00210758  (GOW1 anim_channel_rate 0x11f738, level_sets.cpp) a channel's rate: its first busy entry's (+0x10),
// else 1
f32 anim_channel_rate2(u8* channel) {
    if (u8* e = anim_first_busy(channel)) return f32(*reinterpret_cast<be<f32>*>(e + 0x10));
    return 1.0f;
}

// @gow2 00269184  (GOW1 stack_push_word 0x173e78, flash_inst_ops.cpp) push a word (value type 9) on the action stack
void stack_push_word2(FlashStack* st, u32 word) {
    st->e[s32(st->count)].type = 9;
    st->e[s32(st->count)].off = u16(u32(st->top));
    st->count = s32(st->count) + 1;
    *reinterpret_cast<be<u32>*>(st->data + u32(st->top)) = word;
    st->top = u32(st->top) + 4;
}

}  // namespace gowc::engine

namespace gowc::foe {

// @gow2 00215630  (GOW1 vec_major_axis 0x12399c, stance_speed.cpp) the axis (0 x, 1 y, 2 z) with the largest size;
// ties go to the later axis
s32 vec_major_axis2(engine::Vec4 v) {
    const f32 ax = std::fabs(f32(v.x)), ay = std::fabs(f32(v.y)), az = std::fabs(f32(v.z));
    if (!(ax > ay)) return ay > az ? 1 : 2;
    return ax > az ? 0 : 2;
}

// @gow2 00215688  (GOW1 points_from_position 0x1239f4, stance_speed.cpp) three points (w 1): two at the origin and
// `p`; the word at +0x30 cleared
void points_from_position2(be<f32>* m, const be<f32>* p) {
    m[8] = p[0];
    m[9] = p[1];
    m[10] = p[2];
    m[11] = 1.0f;
    m[4] = 0.0f;
    m[0] = 0.0f;
    m[1] = 0.0f;
    m[2] = 0.0f;
    m[3] = 1.0f;
    m[7] = 1.0f;
    m[5] = 0.0f;
    m[6] = 0.0f;
    m[12] = 0.0f;
}

}  // namespace gowc::foe

namespace gowc::game {

// @gow2 0022cd4c  (GOW1 hfsm_swap_flags 0x13a474, hfsm_record.cpp) the half at +0x1c byte-swapped
void hfsm_swap_flags2(u8* p) { std::swap(p[0x1c], p[0x1d]); }

}  // namespace gowc::game
