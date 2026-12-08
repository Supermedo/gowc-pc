// SuperMedo God of War Collection PC - decompiled GOW1: small engine / render helpers that
// nothing in GOW1 calls: a trail's vector at +0x150, a light target's kind code, a five-argument callback
// invoker, and a voice started with a named sound.
#include <cmath>

#include "gow1/engine/frame_registry.h"
#include "gow1/libm/libm.h"
#include "gow1/engine/object.h"
#include "gow1/engine/sound_voice.h"

namespace gowc::engine {

void* c24_named_find_or_make(const char* name);                    // c26_record.cpp 0x1b35a4
void sound_voice_start(SoundVoice* v, const ObjDef* sound);        // level_sets.cpp 0x1b3424

// @gow1 00149dac  a trail's vector (+0x150..+0x15c) set
void trail_set_vec_150(u8* trail, Vec4 v) {
    auto* d = reinterpret_cast<be<f32>*>(trail + 0x150);
    d[0] = f32(v.x);
    d[3] = f32(v.w);
    d[1] = f32(v.y);
    d[2] = f32(v.z);
}

// @gow1 001429ec  the code of a light target's kind (+0x34): 0 'T', 1 'X', 2 'R', others 0
u32 light_target_kind_code(const u8* t) {
    switch (s16(*reinterpret_cast<const be<s16>*>(t + 0x34))) {
    case 1: return 0x58;
    case 2: return 0x52;
    case 0: return 0x54;
    default: return 0;
    }
}

// @gow1 001b3684  the voice starts the sound named `name` (found, or made from the name)
void sound_voice_start_named(SoundVoice* v, const char* name) {
    sound_voice_start(v, static_cast<const ObjDef*>(c24_named_find_or_make(name)));
}

}  // namespace gowc::engine

namespace gowc::render {

// invoke_callback5 (0x001a649c): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::render

#include "gow1/engine/stopwatch.h"

namespace gowc::engine {

// tag_chain_end (0x001705ec): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

// timed_value_construct (0x00272e78): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

// fieldtest_reset (0x001dce1c): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::engine

namespace gowc::render {

// sphere_box (0x00267ea8): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

// prim_triangle_count (0x002199f0): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::render

namespace gowc::render {

// four_vectors_clear (0x002215f4): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

// mesh_set_stream (0x00216a98): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::render

namespace gowc::engine {

namespace {
ObjHdr* record_obj(const u8* rec) { return ptr<ObjHdr>(u32(*reinterpret_cast<const be<u32>*>(rec + 0x58)) + 4); }
}  // namespace

// @gow1 001cd4c0  a record's object (+0x58) activated when it is not active
void record_obj_activate(const u8* rec) {
    ObjHdr* h = record_obj(rec);
    if (u16(h->state) & kObjStateActive) return;
    ObjClass* c = obj_class_of(h);
    c->vt->activate(c, h);
}

// @gow1 001cdd90  ... deactivated when it is active
void record_obj_deactivate(const u8* rec) {
    ObjHdr* h = record_obj(rec);
    if (!(u16(h->state) & kObjStateActive)) return;
    ObjClass* c = obj_class_of(h);
    c->vt->deactivate(c, h);
}

// @gow1 001cdd04  ... marked for destruction (state bits 1 and 2), destroyed now when it is not active
void record_obj_kill(const u8* rec) {
    ObjHdr* h = record_obj(rec);
    h->state = u16(u16(h->state) | 3);
    if (u16(h->state) & kObjStateActive) return;
    ObjClass* c = obj_class_of(h);
    c->vt->destroy(c, h);
}

}  // namespace gowc::engine

#include "gow1/engine/heap_array.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

void class8_array_dtor(HeapArray* a);   // model_record.cpp 0x359f54

// @gow1 00196c94 @gow2-twin 0028d5dc @gow2-twin 0028d64c @gow1 00196d04  a class 8 record's teardown: its block (+0x6c) freed, its array at +0x10
// destroyed (storage freed)
void class8_record_destruct(u8* r) {
    mem::free(ptr<void>(u32(*reinterpret_cast<const be<u32>*>(r + 0x6c))));
    class8_array_dtor(reinterpret_cast<HeapArray*>(r + 0x10));
}

}  // namespace gowc::engine

#include <cstring>

#include "gow1/vfs/vfs.h"
#include "gow1/vfs/variables.h"

extern "C" gowc::u8 g_006d2120[0x14];          // the frame arenas' list head {next, prev} (frame_arena.cpp)
extern "C" gowc::be<gowc::f32> g_00563a64[4];   // the effects' interpolator rates


namespace gowc::engine {

// @gow1 0014c404  the effects' four interpolator rates as tweak variables in "/Effects/Interpolators"
void effect_interpolator_vars() {
    const char* dir = "/Effects/Interpolators";
    vfs::cursor_find(vfs::g_vfs.cursor.get(), dir);
    vfs::add_f32(dir, "Emitter Rotate", &g_00563a64[0]);
    vfs::add_f32(dir, "Emitter Translate", &g_00563a64[1]);
    vfs::add_f32(dir, "Trail Rotate", &g_00563a64[2]);
    vfs::add_f32(dir, "Trail Translate", &g_00563a64[3]);
}

// frame_arena_unlist (0x001dcf10): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::engine

namespace gowc::render {

// strided_copy (0x0021a468): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::render

namespace gowc::engine {

// fieldtest_sample (0x001dce5c): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::engine

namespace gowc::render {

// light_record_fill (0x00267c70): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::render

namespace gowc::engine {

// frame_def_make (0x001bbacc): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

// obj_deactivate_destroy (GOW1 0xd5590): moved to src/engine/engine/obj_deactivate_destroy.cpp

}  // namespace gowc::engine

// ---- 

namespace gowc::engine {

// point_falloff (0x00267dd0): moved to src/engine/engine/small_engine_shared.cpp (GOW2 shares it)

}  // namespace gowc::engine
