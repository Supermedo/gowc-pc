// SuperMedo God of War Collection PC - decompiled GOW1: system managers (vtable 0x4d48c0). A system is a
// class manager that only counts its active objects (no list); its work is in update_all. Class 10 keeps
// the frame clocks and a small double arena; class 11 runs the frame's start.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/core/ps2clock.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/system_class.h"
#include "gow1/engine/system21.h"
#include "gow1/game/hfsm.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/statics.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a0fcc;   // the last frame's count of ...
extern gowc::be<gowc::u32> g_006a0fd0;   // ... its peak
extern gowc::be<gowc::u32> g_006a0fdc;   // ... counted in the frame
extern gowc::be<gowc::u32> g_006d0864;   // the frame's length so far
extern gowc::be<gowc::u32> g_0052b878;   // set: the frame started (class 11 exists)
extern gowc::be<gowc::u32> g_006d0a18;   // set: an immediate upload went out
extern gowc::be<gowc::u32> g_006d0a24;   // which stream-1 copy this frame writes
extern gowc::be<gowc::u32> g_006d002c;
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
}

namespace gowc::game { void trophy_watch_message(void* instance, const void* msg); }   // trophy_watch.cpp 0xfe8a8
namespace gowc::media { void pads_update(); }   // platform/pad_state.cpp 0x1c10c0
namespace gowc::boot {
u32 loading_frames_off();    // main.cpp
void game_frame_start();     // main.cpp
void video_frame_begin();    // app_init.cpp
void video_frame_counted();
void frame_end_hook();
void video_wait_hook();
}  // namespace gowc::boot

namespace gowc::engine {

namespace {

// a message as the class 21 system builds them on the stack: the type, the four words cleared
HfsmMsg msg21(u16 type) {
    HfsmMsg m;
    m.type = type;
    m._02[0] = m._02[1] = 0;   // (not written on the PS3)
    m.a = 0;
    m.b = 0;
    m.c = 0;
    m.d = 0;
    return m;
}

// fctidz: truncation toward 0, saturating (NaN gives the minimum)
s64 trunc_s64(f32 v) {
    if (v != v) return INT64_MIN;
    if (v >= 9223372036854775808.0f) return INT64_MAX;
    if (v < -9223372036854775808.0f) return INT64_MIN;
    return s64(v);
}


System* sys(ObjClass* c) { return reinterpret_cast<System*>(c); }
void set_root(ObjClass* c) { c->vt = &g_obj_class_root_vt; }

// the system base's slots (system_dtor .. system_find_existing): src/engine/engine/system_base.cpp

#define SYSTEM_VT(reg, update)                                                                          \
    {system_dtor, system_destroy_self, reg, update, system_shutdown, system_create, system_activate,    \
     obj_class_update, system_deactivate, system_destroy, system_slot_28, system_slot_2c,               \
     system_pause_all, system_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,      \
     obj_class_slot_44, obj_class_slot_48, system_alloc, system_slot_50, system_free, system_construct, \
     system_can_free, system_can_deactivate, system_can_activate, system_find_existing}

// the PS2 clock in 512-cycle units, carried past 32 bits into total_a (the carry is 0x10000)
u32 clock_ticks() {
    const u32 t = u32(ps2clock::cycles() >> 9);
    auto& c = ps2clock::g_clock;
    if (u32(c.counters.a) > t) c.total_a = u64(c.total_a) + 0x10000;
    c.counters.a = t;
    return t;
}

// ---- class 10 (0x4d67b0)

// clock_register: src/engine/engine/system_base.cpp

// @gow1 001bd3f0  the frame's start time; the second counter carries into total_b
void clock_update_all(ObjClass*) {
    // (calls 0x1bd2c0, which does nothing)
    auto& c = ps2clock::g_clock;
    u32 t = clock_ticks();
    gowc::render::g_video.frame_start_clock = t + u32(u64(c.total_a));
    clock_ticks();
    if (u32(c.counters.b) != 0) c.total_b = u64(c.total_b) + 0x10000;
    c.counters.b = 0;
    render::vif::frame_arena_swap();
    const u32 n = g_006a0fdc;
    g_006a0fcc = n;
    if (n > u32(g_006a0fd0)) g_006a0fd0 = n;
    g_006a0fdc = 0;
    media::pads_update();   // (the PS3 passes 1, unused)
}

// ---- class 11 (0x4d6738)

}  // namespace

// a frame-end hook (0x1bd2ac sets it, returning the old one; the movie player's frame while a movie is on)
// (g_frame_end_hook 0x6cffc4 and set_frame_end_hook 0x1bd2ac moved to src/engine/engine/system_base.cpp; declared in system_class.h)
be<u32> g_frame_end_clock;      // @gow1 006d0a10 the clock at the frame end

namespace {

// @gow1 001bd574  the frame end: the PS2 GS status bits of the video state (bit 2 the frame went out, bit 3
// cleared after), the first ready packet kicked, the frame end time, the flip when the game draws its own
// frames, and the stream-1 copy swapped (g_006d0a24)
void frame_end() {
    auto& v = gowc::render::g_video;
    v.mode = u32(v.mode) & ~4u;
    if (u32(v._50) != 0) boot::video_wait_hook();
    v.mode = u32(v.mode) | 4u;
    g_006d0a18 = 1;
    boot::frame_end_hook();
    v.mode = u32(v.mode) & ~8u;
    if (g_frame_end_hook) g_frame_end_hook.get()();
    render::vif::kick_first_ready();
    const u32 t = clock_ticks();
    g_frame_end_clock = t + u32(u64(ps2clock::g_clock.total_a));
    if (boot::loading_frames_off() != 0) render::draw_context_flip(render::g_draw_context.get());
    g_006d0a24 = u32(g_006d0a24) ^ 1;
}

// @gow1 001bd6ac @gow2-open 002b21c0
void frame_start_update_all(ObjClass*) {
    boot::video_frame_begin();
    render::vif::frame_arena_callbacks();
    boot::game_frame_start();
    const u32 t = clock_ticks();
    g_0052b878 = 1;
    g_006d0864 = t + u32(u64(ps2clock::g_clock.total_a)) - u32(gowc::render::g_video.frame_start_clock);
    boot::video_frame_counted();
    frame_end();
}


// ---- class 21 (0x4d4810): timed entries counted down each frame, 256 handlers

// (Handler21 / Slot21 / Timed21 / Queued21 / System21: engine/system21.h)

}  // namespace

const ObjClassVt g_clock_vt = SYSTEM_VT(clock_register, clock_update_all);            // @gow1 004d67b0 @gow2-twin 00517280
const ObjClassVt g_frame_start_vt = SYSTEM_VT(system_register, frame_start_update_all);   // @gow1 004d6738 @gow2-twin 00517208

// @gow1 001414b4  a message for an instance, queued for the end of the update (the trophy watch sees it
// first)
void message_post(ObjClass* sys, void* instance, const void* msg) {
    auto* s = reinterpret_cast<System21*>(sys);
    {   // port debug aid (GOWC_MSGLOG): the hit (0x3fc / 0x40f / 0x3f1), used-up (0x40c) and make-again (0x7c)
        // messages and their target's definition name
        static const bool msg_log = std::getenv("GOWC_MSGLOG") != nullptr;
        const u16 id = u16(*static_cast<const be<u16>*>(msg));
        if (msg_log && instance && (id == 0x3fc || id == 0x40f || id == 0x3f1 || id == 0x40c || id == 0x7c)) {
            const u8* def = *reinterpret_cast<const bep<u8>*>(static_cast<const u8*>(instance) + 0x1c);
            std::fprintf(stderr, "msglog f%u id %x amt %d target %08x %s\n", u32(render::g_video.frame), id,
                         s32(*reinterpret_cast<const be<s32>*>(static_cast<const u8*>(msg) + 4)), addr_of(instance),
                         def ? reinterpret_cast<const char*>(def + 0xc) : "-");
        }
        // port debug aid, NOT PS3 behaviour (GOWC_CRATEGOD=1): push objects (definition name with "pushpull")
        // ignore damage: their hit (0x3fc / 0x40f), health-gone (0x3f1) and used-up (0x40c) messages are dropped
        static const bool crate_god = std::getenv("GOWC_CRATEGOD") != nullptr;
        if (crate_god && instance && (id == 0x3fc || id == 0x40f || id == 0x3f1 || id == 0x40c)) {
            const u8* def = *reinterpret_cast<const bep<u8>*>(static_cast<const u8*>(instance) + 0x1c);
            if (def && std::strstr(reinterpret_cast<const char*>(def + 0xc), "pushpull")) return;
        }
    }
    game::trophy_watch_message(instance, msg);
    Queued21& q = s->queue[u16(s->queued)];
    q.target = static_cast<Instance*>(instance);
    std::memcpy(q.msg, msg, sizeof(q.msg));
    s->queued = u16(u16(s->queued) + 1);
}

namespace {

}  // namespace

// @gow1 001410b8  the instance's handler dropped (its owner forgets it), the later ones moved down
void message_handlers_drop(ObjClass* sys, void* instance) {
    auto* s = reinterpret_cast<System21*>(sys);
    if (u16(s->_4630) == 0) return;
    bool found = false;
    for (s32 i = 0; i < s32(u16(s->_4630)); ++i) {
        Handler21& h = s->handlers[i];
        if (!found) {
            if (u32(h.id) != addr_of(instance)) continue;
            *reinterpret_cast<be<u32>*>(h.owner.get() + 0x44) = 0;
            found = true;
        }
        if (i < s32(u16(s->_4630)) - 1 && i < 0xff) {
            h.id = u32(s->handlers[i + 1].id);
            h.owner = s->handlers[i + 1].owner.get();
            if (h.owner) *reinterpret_cast<be<u32>*>(h.owner.get() + 0x44) = addr_of(&h);
        }
    }
    if (!found) return;
    const u32 n = u16(s->_4630);
    s->handlers[n - 1].owner = nullptr;
    s->handlers[n - 1].id = 0;
    s->_4630 = u16(n - 1);
}

// @gow1 0014137c  everything for an instance dropped: its queued messages, its timed ones, its handler
void message_forget(ObjClass* sys, void* instance) {
    auto* s = reinterpret_cast<System21*>(sys);
    Queued21* q = s->queue;
    Queued21* end = q + u16(s->queued);
    while (q != end) {
        if (q->target.get() == instance) {
            // (moves one entry more than are left, as on the PS3)
            std::memmove(q, q + 1, size_t(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(q)));
            --end;
            s->queued = u16(u16(s->queued) - 1);
        } else {
            ++q;
        }
    }
    const u32 count = u16(s->timed_count);
    if (count != 0) {
        u32 seen = 0;
        for (int i = 0; i < 0x100; ++i) {
            if (seen >= count) break;
            Timed21& t = s->timed[i];
            if (!u32(t.id)) continue;
            ++seen;
            if (u32(t.id) != addr_of(instance)) continue;
            t.id = 0;
            s->timed_count = u16(u16(s->timed_count) - 1);
        }
    }
    message_handlers_drop(sys, instance);
}

namespace {

// @gow1 001419d0  an instance's handler fired by a message: its instance is told 0x76 (when the message's
// +0x30 bit 0 is set) and then 0x75, each with the message's address
void handler21_fire(Handler21* h, void* msg) {
    if (*reinterpret_cast<be<u32>*>(static_cast<u8*>(msg) + 0x30) & 1u) {
        HfsmMsg m = msg21(0x76);
        m.a = addr_of(msg);
        message_post(g_006cffd0[21].get(), ptr<void>(u32(h->id)), &m);
    }
    HfsmMsg m = msg21(0x75);
    m.a = addr_of(msg);
    message_post(g_006cffd0[21].get(), ptr<void>(u32(h->id)), &m);
}
const Handler21Vt k_handler21_vt = {handler21_fire};   // @gow1 004d4800

// system21_dtor, system21_destroy_self: src/engine/engine/system_base.cpp
// @gow1 001417f8  the running slots' frame (bit 3 of their flags), until all running ones were seen
void system21_run_slots(System21* s) {
    u32 seen = 0;
    for (u32 i = 0; i < 16; ++i) {
        if (s32(seen) >= s32(u16(s->slots_running))) return;
        if (s->slots[i].flags & 8) {
            touch_slot_frame(&s->slots[i]);
            ++seen;
        }
    }
}

// system21_deliver (0x141a90), level_listeners_call (0x13bb50), levels_listeners_call (0x13c2c4) and
// set_listeners_call (0x13c408) moved to src/engine/engine/listeners.cpp

// @gow1 00141d1c
void system21_update_all(ObjClass* c) {
    auto* s = reinterpret_cast<System21*>(c);
    const u32 arg = g_006d002c;
    if (u32(s->paused)) return;
    const u16 n = s->timed_count;
    if (n) {
        const f32 step = g_0052b750;
        u16 seen = 0;
        for (int i = 0; i < 0x100 && seen < n; ++i) {
            Timed21& t = s->timed[i];
            if (!u32(t.id)) continue;
            ++seen;
            const f32 left = f32(t.timer) - step;
            t.timer = left;
            if (left <= 0.0f) {
                // 0x74: the timer's index, and how far past its end it ran in milliseconds
                HfsmMsg out = msg21(0x74);
                out.a = u32(i);
                out.b = u32(s32(trunc_s64(left * -1000.0f)));
                message_post(c, ptr<void>(u32(t.id)), &out);
                t.id = 0;
                s->timed_count = u16(u16(s->timed_count) - 1);
            }
        }
    }
    system21_run_slots(s);
    system21_deliver(s);
    HfsmMsg frame = msg21(0x64);   // every listener's frame message
    set_listeners_call(ptr<LevelSet>(arg), &frame);
}
// system21_pause_all, system21_resume_all: src/engine/engine/system_base.cpp

const ObjClassVt g_system21_vt = {   // @gow1 004d4810 @gow2-twin 00515508
    system21_dtor, system21_destroy_self, system_register, system21_update_all, system_shutdown,
    system_create, system_activate, obj_class_update, system_deactivate, system_destroy, system_slot_28,
    system_slot_2c, system21_pause_all, system21_resume_all, obj_class_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, system_alloc, system_slot_50, system_free,
    system_construct, system_can_free, system_can_deactivate, system_can_activate, system_find_existing};

}  // namespace

const ObjClassVt g_system_vt = SYSTEM_VT(system_register, system_update_all);   // @gow1 004d48c0

// ---- the world's levels (WorldLevel, world_class.cpp): systems that are not registered and stamp their slot
namespace {
// @gow1 003971e4 @gow2-twin 0042bb44
void world_level_register(ObjClass*) {}
// @gow1 003971d4 @gow2-twin 0042e150 @gow2-twin 0042bb34
bool world_level_construct(ObjClass* c, ObjHdr* o, const ObjDef*) {
    o->slot = u16(u32(s32(c->_20)));
    return true;
}
}  // namespace

#define WORLD_LEVEL_VT(dtor, destroy)                                                                           {dtor, destroy, world_level_register, system_update_all, system_shutdown, system_create, system_activate,      obj_class_update, system_deactivate, system_destroy, system_slot_28, system_slot_2c, system_pause_all,        system_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,                obj_class_slot_48, system_alloc, system_slot_50, system_free, world_level_construct, system_can_free,          system_can_deactivate, system_can_activate, system_find_existing}
const ObjClassVt g_world_level_base_vt = WORLD_LEVEL_VT(world_level_base_dtor, world_level_base_destroy_self);   // @gow1 004d6fa8 @gow2-twin 005175b0
const ObjClassVt g_world_level_vt = WORLD_LEVEL_VT(world_level_dtor, world_level_destroy_self);        // @gow1 004d6f30
void system_init(System* s, const ObjDef* def) { system_construct_hdr(s, def); }

// clock_system_alloc, frame_start_system_alloc: src/engine/engine/system_base.cpp

// @gow1 00141ebc @gow1 00141890  (class 21 in 0x1bbf84; two identical C1/C2 copies)
void system21_construct(void* obj, const ObjDef* def) {
    auto* s = static_cast<System21*>(obj);
    system_construct_hdr(s, def);
    s->vt = &g_system21_vt;
    for (auto& h : s->handlers) h.vt = &k_handler21_vt;
    std::memset(s->timed, 0, sizeof(s->timed));
    std::memset(s->queue, 0, sizeof(s->queue));
    std::memset(s->slots, 0, sizeof(s->slots));
    s->slots_running = 0;
    s->paused = 0;
    s->_4630 = 0;
    s->timed_count = 0;
    s->queued = 0;
}

}  // namespace gowc::engine
