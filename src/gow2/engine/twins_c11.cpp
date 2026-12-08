// SuperMedo God of War Collection PC - decompiled GOW2: GOW2 build copies of small GOW1
// functions whose GOW2 code is the same ("closed" pairs, or "open" ones whose differing callee is now done) but whose
// GOW1 files the gow2 target does not compile. render::render_shutdown keeps its GOW1 name (main_shutdown calls it;
// it was a link stub); the others get a 2. Each checked against the asm.
#include "gowc/types.h"
#include "gow1/core/log.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/trophy.h"
#include "gow1/render/draw_context.h"
#include "gow1/sound/sound_init.h"
#include "platform/exit_trace.h"
#include "sdk/ps3_api.h"

namespace gowc::ps3std {
[[noreturn]] void exit_final(s32 code);   // _Exit, GOW2 0x36e3c8 (crt_atexit.cpp)
}

namespace gowc::engine {
extern ModelPass g_model_pass;   // 0x7f3f70 (class_updates.cpp)
void class8_array_dtor(HeapArray* a);   // 0x3a688c (heap_arrays.cpp)
void* instance_cache_find_named2(const char* name);   // 0x24dc54 (instance2.cpp)
Instance* instance_level_find_node2(InstanceLevel* l, ObjClass* parent, u32 node_id);   // 0x253564 (instance_level2.cpp)
}  // namespace gowc::engine

namespace gowc::render {

// @gow2 002b52c8  (GOW1 pad_end 0x1c08f8, screen_fade.cpp) the pad library closed; an error is logged
void pad_end2() {
    if (const s32 r = cellPadEnd()) core::log_printf("ERROR: cellPadEnd () error %d\n", r);
}

// @gow2 00242370  (GOW1 render_shutdown 0x14f43c, screen_fade.cpp) the game's shutdown: pads, trophies, a last flip,
// sound, then _Exit(1). GOW2 has no fade pass clear after the _Exit.
void render_shutdown() {
    pad_end2();
    platform::trophy_shutdown();
    draw_context_flip_and_wait(g_draw_context.get());
    sound::platform_shutdown();
    platform::exit_trace::note("game shutdown: the system asked the game to exit, _Exit(1)");   // PC diagnostics
    ps3std::exit_final(1);
}

}  // namespace gowc::render

namespace gowc::engine {

namespace {
u8* p8(u32 a) { return ptr<u8>(a); }
be<u32>& w(void* b, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(b) + off); }
}  // namespace

// @gow2 002858c8  (GOW1 model_pass_reset 0x18f5b0, render_misc_b.cpp) the model pass's first word cleared; 0
s32 model_pass_reset2() {
    g_model_pass._00 = 0;
    return 0;
}

// @gow2 0028d5dc @gow2 0028d64c  (GOW1 class8_record_destruct 0x196c94, small_engine_b.cpp; two copies) a class 8
// record's teardown: its block (+0x6c) freed, its array at +0x10 destroyed (inlined: storage freed)
void class8_record_destruct2(u8* r) {
    mem::free(ptr<void>(u32(w(r, 0x6c))));
    class8_array_dtor(reinterpret_cast<HeapArray*>(r + 0x10));
}

// @gow2 0024dd48  (GOW1 instance_cache_has_named 0x15a8d4, instance.cpp) 1: the named definition has a cache entry
// somewhere up the level chain
s32 instance_cache_has_named2(const char* name) { return instance_cache_find_named2(name) != nullptr ? 1 : 0; }

// @gow2 0025372c  (GOW1 level_class_find_node 0x1601ac, instance_level_b.cpp) the first instance with node id
// `node_id` under `parent` in any level of the class (its active list +0x24, links 0xc into each level; link 8: none)
Instance* level_class_find_node2(ObjClass* c, ObjClass* parent, u16 node_id) {
    for (u32 link = w(c, 0x24); link != 0; link = w(p8(link), 0)) {
        auto* il = link == 8 ? nullptr : ptr<InstanceLevel>(link - 0xc);
        if (Instance* in = instance_level_find_node2(il, parent, node_id)) return in;
    }
    return nullptr;
}

// @gow2 0042bd70  (GOW1 world_level_base_dtor 0x3974f4, world_class.cpp) the world level base's destructor: its
// ring's nodes (+0x38) back to pool_12, the ring self-linked, then the root class table. The PS3 first stores the
// base's own table 0x5175b0, overwritten at once.
void world_level_base_dtor2(ObjClass* c) {
    auto* head = reinterpret_cast<SelfRing*>(reinterpret_cast<u8*>(c) + 0x38);
    for (SelfRing* n = head->next.get(); n != head;) {
        SelfRing* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    head->next = head;
    head->prev = head;
    c->vt = &g_obj_class_root_vt;
}

// @gow2 0042be68  (GOW1 world_level_base_destroy_self 0x397410) the destructor above, then freed
void world_level_base_destroy_self2(ObjClass* c) {
    world_level_base_dtor2(c);
    mem::free_checked(c);
}

// @gow2 004292f8  (GOW1 world_level_base_can_deactivate 0x391424, world_class.cpp) slot 0x60 of the world level base:
// the last user (+0x30) deactivates the ring's (+0x38) active objects (each node's +8 object, its header at +4) and
// says yes; while others use it: no (a level marked for destruction: +0x2c one less). The level is the header - 4.
// NB the PS3 reads a null header's level at -4 too.
bool world_level_base_can_deactivate2(ObjClass*, ObjHdr* o) {
    u8* l = o ? reinterpret_cast<u8*>(o) - 4 : nullptr;
    w(l, 0x30) = u32(w(l, 0x30)) - 1;
    if (u32(w(l, 0x30)) != 0) {
        if (u16(o->state) & kObjStateDestroy) w(l, 0x2c) = u32(w(l, 0x2c)) - 1;
        return false;
    }
    const u32 head = addr_of(l) + 0x38;
    for (u32 n = w(l, 0x38); n != head;) {
        const u32 next = w(p8(n), 0);
        const u32 obj = w(p8(n), 8);
        ObjHdr* h = obj ? ptr<ObjHdr>(obj + 4) : nullptr;
        if (h && (u16(h->state) & kObjStateActive)) {   // (the PS3 reads a null one's state at 4)
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
        n = next;
    }
    return true;
}

}  // namespace gowc::engine

namespace gowc::game {
struct SavedObj;
void saved_obj_dtor2(void* o);   // 0x3a7260 (records_save2.cpp)

// @gow2 0039ba50  (GOW1 saved_obj_destroy 0x34ddc8, behaviours.cpp) the base saved object's deleting destructor:
// back to the base table (0x5112f0), freed
void saved_obj_destroy2(SavedObj* o) {
    saved_obj_dtor2(o);
    mem::free_checked(o);
}
}  // namespace gowc::game
