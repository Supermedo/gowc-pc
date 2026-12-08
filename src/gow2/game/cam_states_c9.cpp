// SuperMedo God of War Collection PC - decompiled GOW2: the camera scripts' states and small helpers near them
//: the SCR_CameraShake / SCR_CameraSway states (scr_first_runs2.cpp makes them), two matrix
// blends, and two level-heap pool frees. Each checked against the asm.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "engine/mem/heap.h"
#include <cmath>
#include <cstdio>

extern "C" {
extern gowc::be<gowc::u32> g_007f0e78[5];   // the effect of each kind: 0 CameraFilter, 1 Fog, 2 FSWarp, 3 Bloom, 4 CameraSway
extern gowc::u8 g_0058cd9c[];               // the "GrowCharInstanceData" dyna descriptor (unit_inits.cpp)
extern gowc::u8 g_0058cfb4[];               // the "ConcussionInstanceData" dyna descriptor (unit_inits.cpp)
}

namespace gowc::engine {
void* find_named2(const char* name, u8* level);       // 0x23301c (named_find.cpp)
void model_alloc_world_joints2(Model* m);             // 0x257a44 (model2.cpp)
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);   // 0x2abbb8 (dyna_pool.cpp)
}  // namespace gowc::engine

namespace gowc::game {
void word_pair_clear(u8* p);                // 0x5675c (unit_inits.cpp)
void cam_shake_start2(u8* slot, u32 def);   // 0x56784 (follow_cam2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
}  // namespace

// @gow2 00100b78 @gow2 00100d24  SCR_CameraShake's state (0x10 bytes): cleared, then the shake named by the script's
// words started on it
void camera_shake_state_c9(u32 state, engine::C4Obj*, u32 words) {
    u8* s = ptr<u8>(state);
    word_pair_clear(s);
    cam_shake_start2(s, addr_of(engine::find_named2(ptr<const char>(words), nullptr)));
}

// @gow2 00100d84 @gow2 00100ea4  SCR_CameraSway's state (0x54 bytes): +0x50 the object; the owner's model gets its
// world joints; kind 0xd, 4, the CameraSway effect (+8), class 22's slot 18 (+0xc); registered in the current frame
// as "FSE_" and the object's name past its first four characters (an older entry of that name dropped first)
void camera_sway_state_c9(u32 state, engine::C4Obj* o) {
    u8* s = ptr<u8>(state);
    u8* ob = reinterpret_cast<u8*>(o);
    w(s, 0x50) = addr_of(ob);
    engine::model_alloc_world_joints2(ptr<engine::Model>(u32(w(ptr<u8>(u32(w(ob, 0x18))), 0xfc))));
    w(s, 0) = 0xdu;
    w(s, 4) = 4u;
    w(s, 8) = u32(g_007f0e78[4]);
    engine::ObjClass* c22 = engine::class_by_type(22);
    w(s, 0xc) = c22->vt->slot_48(c22);
    char name[0x40];   // (the PS3's stack buffer)
    std::snprintf(name, sizeof name, "FSE_%s", ptr<const char>(u32(w(ob, 0x1c)) + 0xc));
    if (engine::frame_has(engine::current_frame(), name)) engine::frame_remove(engine::current_frame(), name);
    engine::frame_register(engine::current_frame(), name, state);
}

// @gow2 00100fb0  the matrix at out +0x10 = the one at m +0x10 blended towards the identity by t
void mat_blend_identity_c9(f32 t, u8* m, u8* out) {
    for (u32 i = 0; i < 16; ++i) {
        const f32 a = f(m, 0x10 + i * 4);
        const f32 target = (i % 5 == 0) ? 1.0f : 0.0f;
        f(out, 0x10 + i * 4) = std::fmaf(t, target - a, a);
    }
}

// @gow2 001010c8  the matrix at out +0x10 = the ones at a +0x10 and b +0x10 blended by t
void mat_blend_c9(f32 t, u8* a, u8* b, u8* out) {
    for (u32 i = 0; i < 16; ++i) {
        const f32 x = f(a, 0x10 + i * 4);
        f(out, 0x10 + i * 4) = std::fmaf(t, f32(f(b, 0x10 + i * 4)) - x, x);
    }
}

// @gow2 00101720  a "GrowCharInstanceData" state back to the pool of the level's heap (+0x9c)
void grow_state_level_free_c9(void* s, u8* level) {
    if (mem::Pool* p = engine::dyna_pool_find(g_0058cd9c, ptr<mem::Heap>(u32(w(level, 0x9c))))) mem::pool_free(p, s);
}

// @gow2 0010461c  a "ConcussionInstanceData" state back to the pool of the level's heap (+0x9c)
void conc_state_level_free_c9(void* s, u8* level) {
    if (mem::Pool* p = engine::dyna_pool_find(g_0058cfb4, ptr<mem::Heap>(u32(w(level, 0x9c))))) mem::pool_free(p, s);
}

}  // namespace gowc::game
