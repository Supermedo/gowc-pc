// SuperMedo God of War Collection PC - decompiled GOW2: the class manager a class definition makes, by the
// definition's class id (GOW1: src/gow1/engine/server_class.cpp class_manager_alloc 0x1bbf84). GOW2 numbers
// its classes 0..0x1b (GOW1 1..33) and inlines more of the managers' constructors; the inlined ones are left as
// placeholders named by their case's address in 0x2b0dcc until they are decompiled.
#include "gow1/platform/pad_state.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "engine/engine/server.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/system_class.h"
#include "gow1/core/ps2clock.h"
#include "gow1/render/video.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/vif_packet.h"

extern "C" {
// not decompiled yet (GOW2): the managers' constructors
// the world's open slots (vtable 0x5170c0; the closed ones: src/engine/engine/class_set.cpp), not decompiled yet (GOW2)
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// the clock's and the frame start's updates' callees (not decompiled yet)
// fn_002d6b84 = vif::frame_arena_callbacks (src/engine/render/vif_writer.cpp)
// fn_000b7bf8 = boot::game_frame_start2 (src/gow2/boot/frame_start2.cpp)
extern gowc::be<gowc::u32> g_008226c4;   // set: an immediate upload went out (GOW1 0x6d0a18)
extern gowc::be<gowc::u32> g_008226d0;   // the frame's buffer parity (GOW1 0x6d0a24)
extern gowc::be<gowc::u32> g_007f2e54, g_007f2e58, g_007f2e64;   // GOW1 0x6a0fcc / 0x6a0fd0 / 0x6a0fdc
extern gowc::be<gowc::u32> g_0056bb14;   // set: the frame started (GOW1 0x52b878)
extern gowc::be<gowc::u32> g_00822658;   // the frame start's time (GOW1 0x6d0864)
// the default level's slots (vtable 0x5174c0; GOW1 world_class.cpp g_default_level_vt 0x4d6eb8)
gowc::u32 level_slot_38_zero2(ObjClass*);   // level_slot_38 (vslots_hi2.cpp)
}

namespace gowc::boot {
void frame_end_hook();        // 0x2b6e68 (src/gow1/boot/app_init.cpp, empty)
void video_wait_hook();       // 0x2d5c80 (empty)
u32 loading_frames_off2();    // 0xb34b8 (src/gow2/boot/legal_screens.cpp)
void game_frame_start2();    // 0xb7bf8 (src/gow2/boot/frame_start2.cpp)
void video_frame_begin();     // 0x2b6e84 (src/gow1/boot/app_init.cpp)
void video_frame_counted();   // 0x2b6e6c
}

namespace gowc::render {
void draw_system_construct2(void* obj, const engine::ObjDef* def);   // class 2 (src/gow2/render/draw_system.cpp)
}

namespace gowc::engine {

ObjHdr* world_level_make_def2(ObjClass*, void* rec, const ObjDef* def);   // 0x42bb48 (world_level2.cpp)
ObjHdr* world_level_alloc2(ObjClass*, const ObjDef* def);                // 0x2bbcf4
bool world_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def);   // 0x42c1d8
bool world_level_can_free2(ObjClass* c, ObjHdr* o);                       // 0x42bf04 (world_level2.cpp)
void world_level_free2(ObjClass*, ObjHdr* o);
bool world_level_can_activate2(ObjClass*, ObjHdr* o);                   // 0x2bc654 (world_level2.cpp)                             // 0x2bb3ac (world_level2.cpp)
bool world_level_can_deactivate2(ObjClass*, ObjHdr*);   // 0x2bbd68 (world_level2.cpp)
void world_push2(ObjClass* c, ObjHdr* level);   // 0x42a408
ObjHdr* world_pop2(ObjClass* c);                  // 0x4295b8

// the world's class (GOW2 0x5170c0; GOW1 world_class.cpp g_world_vt 0x4d65f0)
const ObjClassVt g_world_vt2 = {
    world_dtor, world_destroy_self, world_register, world_update_all, set_shutdown, set_create,
    set_activate, set_update, set_deactivate, set_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),
    reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, world_push2, reinterpret_cast<u32 (*)(ObjClass*)>(world_pop2), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(world_make_default), nullptr, nullptr, nullptr, nullptr,
};

// the default level's class (GOW2 0x5174c0; GOW1 world_class.cpp g_default_level_vt 0x4d6eb8)
const ObjClassVt g_default_level_vt2 = {
    level_base_dtor, level_base_destroy_self, level_register, level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(world_level_make_def2),
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_slot_38_zero2, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, world_level_alloc2, obj_class_slot_50, world_level_free2,
    world_level_construct_obj2, reinterpret_cast<bool (*)(ObjClass*)>(world_level_can_free2), world_level_can_deactivate2, world_level_can_activate2, level_find_existing,
};

// GOW2's systems: the GOW1 system table's bodies (GOW2 keeps one copy of each empty / "return 0 / 1" body and
// points the slots of the same shape at it)
#define GOWC_SYSTEM_VT2(reg, update)                                                                        {system_dtor, system_destroy_self, reg, update, system_shutdown, system_create, system_activate,         obj_class_update, system_deactivate, system_destroy, system_slot_28, system_slot_2c,                    system_pause_all, system_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,           obj_class_slot_44, obj_class_slot_48, system_alloc, system_slot_50, system_free, system_construct,      system_can_free, system_can_deactivate, system_can_activate, system_find_existing}
// class 10, the clocks (GOW2 0x517280; GOW1 g_clock_vt 0x4d67b0)
void gs_copies_flip2();   // 0x2802ec (src/gow2/render/gs_state.cpp)

namespace {

// inlined: the PS2 clock in 512-cycle units, carried past 32 bits (GOW1 system_class.cpp clock_ticks)
u32 clock_ticks2() {
    const u32 t = u32(ps2clock::cycles() >> 9);
    auto& c = ps2clock::g_clock;
    if (u32(c.counters.a) > t) c.total_a = u64(c.total_a) + 0x10000;
    c.counters.a = t;
    return t;
}

// @gow2 002b20a8  GOW1 clock_update_all 0x1bd3f0: the frame's start time, the second counter carried, the frame
// arenas swapped, the GS copies flipped (GOW2), the pads read
void clock_update_all2(ObjClass*) {
    // (calls 0x2b1dc8, which does nothing)
    auto& c = ps2clock::g_clock;
    const u32 t = clock_ticks2();
    render::g_video.frame_start_clock = t + u32(u64(c.total_a));
    clock_ticks2();
    if (u32(c.counters.b) != 0) c.total_b = u64(c.total_b) + 0x10000;
    c.counters.b = 0;
    render::vif::frame_arena_swap();
    const u32 n = g_007f2e64;
    g_007f2e54 = n;
    if (n > u32(g_007f2e58)) g_007f2e58 = n;
    g_007f2e64 = 0;
    gs_copies_flip2();
    media::pads_update();   // (GOW2 passes 1; pad_read does not read it)
}

// @gow2 002b1dd8  GOW1 frame_end 0x1bd574: the PS2 GS status bits of the video state (bit 2 the frame went out, bit 3
// cleared after), the first ready packet kicked, the frame end time, the flip when the game draws its own frames,
// and the buffer parity swapped. GOW2 waits on the video when mode bit 0x20 is set (GOW1: Video::_50).
void frame_end2() {
    auto& v = render::g_video;
    const u32 wait = u32(v.mode) & 0x20;
    v.mode = u32(v.mode) & ~4u;
    if (wait != 0) boot::video_wait_hook();
    v.mode = u32(v.mode) | 4u;
    g_008226c4 = 1;
    boot::frame_end_hook();
    v.mode = u32(v.mode) & ~8u;
    if (g_frame_end_hook) g_frame_end_hook.get()();
    render::vif::kick_first_ready();
    const u32 t = clock_ticks2();
    v._68 = t + u32(u64(ps2clock::g_clock.total_a));   // 0x8226b4 the clock at the frame end
    if (boot::loading_frames_off2() != 0) render::draw_context_flip(render::g_draw_context.get());
    g_008226d0 = u32(g_008226d0) ^ 1;
}

// @gow2 002b21c0  GOW1 frame_start_update_all 0x1bd6ac
void frame_start_update_all2(ObjClass*) {
    boot::video_frame_begin();
    render::vif::frame_arena_callbacks();
    boot::game_frame_start2();
    const u32 t = clock_ticks2();
    g_0056bb14 = 1;
    g_00822658 = t + u32(u64(ps2clock::g_clock.total_a)) - u32(render::g_video.frame_start_clock);
    boot::video_frame_counted();
    frame_end2();
}

}  // namespace

const ObjClassVt g_clock_vt2 = GOWC_SYSTEM_VT2(clock_register, clock_update_all2);
// class 11, the frame start (GOW2 0x517208; GOW1 g_frame_start_vt 0x4d6738)
const ObjClassVt g_frame_start_vt2 = GOWC_SYSTEM_VT2(system_register, frame_start_update_all2);
#undef GOWC_SYSTEM_VT2

// class 1's set constructor and class 3's table: src/gow2/engine/level_tables.cpp
void instance_set_construct2(void* obj, const ObjDef* def);
void hfsm_set_construct2(void* obj, const ObjDef* def);   // class 20, the HFSMs
void levels_set_construct2(void* obj, const ObjDef* def);   // class 16, the collision levels
void c4_set_construct2(void* obj, const ObjDef* def);
void c8_set_construct2(void* obj, const ObjDef* def);
void c12_set_construct2(void* obj, const ObjDef* def);
void sound_set_construct2(void* obj, const ObjDef* def);
void c21_set_construct2(void* obj, const ObjDef* def);   // class 27, the render server's 0x1b (render_sets.cpp)
void render_server_construct2(void* obj, const ObjDef* def);   // class 13 (render_server.cpp)   // class 21 (src/gow2/sound/sound_set.cpp)   // the textures (level_tables.cpp)
void c20_set_construct2(void* obj, const ObjDef* def);
void c30_set_construct2(void* obj, const ObjDef* def);
ObjHdr* lights_set_alloc2(const ObjDef* def);   // cases 6, 7, 9 (inlined): level_tables.cpp
ObjHdr* c7_set_alloc2(const ObjDef* def);
ObjHdr* c9_set_alloc2(const ObjDef* def);
void system21_construct2(void* obj, const ObjDef* def);   // class 19, the post office (post_office.cpp)
extern const ObjClassVt g_class3_set_vt2;

namespace {
// (case 22, inlined in 0x2b0dcc) the world: GOW1 world_class.cpp world_alloc 0x1bd04c, the same code (the
// level index at +0xc8 is a byte in GOW2)
ObjHdr* world_alloc2(const ObjDef* def) {
    auto* w = static_cast<World*>(mem::alloc(sizeof(World)));
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = &g_world_vt2;   // (0x5171a0, then 0x5170c0)
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->base_slot = 0;
    w->_cc = u32(d[5]);
    w->hdr.guard = u32(d[4]);
    w->pool = mem::pool_create(mem::heap_current(), 0x10, 4, 0, 8);
    w->_dc = 0;
    return &w->hdr;
}

// (case 3, inlined in 0x2b0dcc) the animation players: GOW1 world_class.cpp class3_set_alloc 0x1bc150
ObjHdr* class3_set_alloc2(const ObjDef* def) {
    auto* w = static_cast<Class3Set*>(mem::alloc(sizeof(Class3Set)));
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = &g_class3_set_vt2;   // (0x511688, then 0x514fa8)
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->base_slot = 0;
    w->_cc = u32(d[5]);
    w->hdr.guard = u32(d[4]);
    child_slot_assign(3);
    return &w->hdr;
}

ObjHdr* make(u32 size, void (*ctor)(void*, const ObjDef*), const ObjDef* def) {
    void* o = mem::alloc(size);
    ctor(o, def);
    return o ? reinterpret_cast<ObjHdr*>(static_cast<u8*>(o) + 4) : nullptr;
}
}  // namespace

// @gow2 002b0dcc
ObjHdr* class_manager_alloc2(ObjClass*, const ObjDef* def) {
    const u32 cls = (u32(*reinterpret_cast<const be<u32>*>(def)) >> 16) & 0xfff;
    switch (cls) {
    case 1: return make(0x11c, instance_set_construct2, def);
    case 2: return make(0x16c, render::draw_system_construct2, def);
    case 3: return class3_set_alloc2(def);
    case 4: return make(0xd8, c4_set_construct2, def);
    case 5: return server_alloc(nullptr, def);   // inlined
    case 6: return lights_set_alloc2(def);
    case 7: return c7_set_alloc2(def);
    case 8: return make(0xd8, c8_set_construct2, def);
    case 9: return c9_set_alloc2(def);
    case 10: return clock_system_alloc(def);         // inlined
    case 11: return frame_start_system_alloc(def);   // inlined
    case 12: return make(0xd8, c12_set_construct2, def);
    case 13: return make(0x4c, render_server_construct2, def);
    case 16: return make(0xd8, levels_set_construct2, def);
    case 18: return make(0xd8, c20_set_construct2, def);
    case 19: return make(0x3834, system21_construct2, def);
    case 20: return make(0xd8, hfsm_set_construct2, def);
    case 21: return make(0xd8, sound_set_construct2, def);
    case 22: return world_alloc2(def);
    case 25: return make(0xd8, c30_set_construct2, def);
    case 27: return make(0xd8, c21_set_construct2, def);
    default: return nullptr;   // 0, 14, 15, 17, 23, 24, 26 and above 0x1b
    }
}

}  // namespace gowc::engine
