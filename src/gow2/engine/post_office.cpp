// SuperMedo God of War Collection PC - decompiled GOW2: class 19, the message post office (GOW1 class 21,
// src/gow1/engine/system_class.cpp + system21.h). GOW2's has only the timers and the message queue (no touch
// slots, no handlers): System21 has a per-game layout.
#include "gow1/engine/system21.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"

extern "C" {
using gowc::engine::ObjClass;
// not decompiled yet (GOW2)
extern gowc::be<gowc::f32> g_0056baec;   // the frame's step in seconds (GOW1 0x52b750)
}

namespace gowc::game { void trophy_watch_message2(void* instance, const void* msg); }   // 0x149414 (trophy_watch2.cpp)

namespace gowc::game { extern s32 g_b193_watch; }   // (PC test aid, b193; creature_grab2.cpp)
namespace gowc::engine {

void message_post2(ObjClass* sys, void* instance, const void* msg);

namespace {
// fctidz: truncation toward 0, saturating (NaN gives the minimum)
s64 fctidz(f32 v) {
    if (v != v) return INT64_MIN;
    if (v >= 9223372036854775808.0f) return INT64_MAX;
    if (v < -9223372036854775808.0f) return INT64_MIN;
    return s64(v);
}
}  // namespace

// @gow2 00234bd0  GOW1 system21_update_all 0x141d1c without the touch slots: the timers counted down (one that
// ran out posts message 0x74 with its index and how far past its end it ran, in milliseconds), the queued
// messages delivered, then every listener's frame message (0x64)
void system21_update_all2(ObjClass* c) {
    auto* s = reinterpret_cast<System21*>(c);
    const u32 arg = addr_of(engine::obj_class_by_index(20));   // the HFSMs' class (0x822018, class table +0x50)
    if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl && game::g_b193_watch > 0) {   // (PC test aid, b193)
        static u32 k = 99;
        if (k != u32(s->paused) && (k = u32(s->paused), true)) std::fprintf(stderr, "s21 paused %u timed %u queued %u\n", u32(s->paused), u32(u16(s->timed_count)), u32(u16(s->queued)));
    }
    if (u32(s->paused)) return;
    const u16 n = s->timed_count;
    if (n) {
        const f32 step = g_0056baec;
        u16 seen = 0;
        for (int i = 0; i < 0x100 && seen < n; ++i) {
            Timed21& t = s->timed[i];
            if (!u32(t.id)) continue;
            ++seen;
            const f32 left = f32(t.timer) - step;
            t.timer = left;
            if (left <= 0.0f) {
                HfsmMsg out{};
                out.type = 0x74;
                out.a = u32(i);
                out.b = u32(s32(fctidz(left * -1000.0f)));
                message_post2(c, ptr<void>(u32(t.id)), &out);
                t.id = 0;
                s->timed_count = u16(u16(s->timed_count) - 1);
            }
        }
    }
    system21_deliver(s);
    HfsmMsg frame{};
    frame.type = 0x64;
    set_listeners_call(ptr<LevelSet>(arg), &frame);
}

// GOW2 0x515508 (GOW1 g_system21_vt 0x4d4810)
const ObjClassVt g_system21_vt2 = {
    system21_dtor, system21_destroy_self, system_register, system21_update_all2, system_shutdown,
    system_create, system_activate, obj_class_update, system_deactivate, system_destroy, system_slot_28,
    system_slot_2c, system21_pause_all, system21_resume_all, obj_class_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, system_alloc, system_slot_50, system_free,
    system_construct, system_can_free, system_can_deactivate, system_can_activate, system_find_existing};

// @gow2 00234d68 @gow2 00234844  (class 19 in 0x2b0dcc) GOW1 system21_construct 0x141ebc without the handlers and slots
void system21_construct2(void* obj, const ObjDef* def) {
    auto* s = static_cast<System21*>(obj);
    system_construct_hdr(s, def);   // (the mid table 0x515580 between)
    std::memset(s->timed, 0, sizeof(s->timed));
    s->vt = &g_system21_vt2;
    std::memset(s->queue, 0, sizeof(s->queue));
    s->paused = 0;
    s->timed_count = 0;
    s->queued = 0;
}

// @gow2 0023463c  GOW1 timer_start 0x140f3c over GOW2's layout: the first free timer of the 256 counts `ms` down for
// the instance `id`; its index, or -1 when all are taken
s32 timer_start2(System21* s, u32 id, u32 ms) {
    for (s32 i = 0; i < 0x100; ++i) {
        Timed21& t = s->timed[i];
        if (u32(t.id) != 0) continue;
        t.id = id;
        t.timer = f32(ms) / 1000.0f;
        s->timed_count = u16(u16(s->timed_count) + 1);
        return i;
    }
    return -1;
}

// @gow2 002346c0  GOW1 timer_stop: timer i, when it still counts for the instance `id`, freed
void timer_stop2(System21* s, u32 id, s32 i) {
    Timed21& t = s->timed[i];
    if (u32(t.id) != id) return;
    s->timed_count = u16(u16(s->timed_count) - 1);
    t.id = 0;
}

// @gow2 0022db48  GOW1 hfsm_timer_stop: the HFSM owner's timer i stopped
void hfsm2_timer_stop(Hfsm* h, s32 i) {
    const u32 owner = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0x1c);
    timer_stop2(reinterpret_cast<System21*>(engine::obj_class_by_index(19)), owner, i);
}

// @gow2 0022ce8c  GOW1 hfsm_timer_start 0x13ab68: a timer for the HFSM's owner (+0x1c) at the post office (class 19)
s32 hfsm2_timer_start(Hfsm* h, u32 ms) {
    const u32 owner = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0x1c);
    return timer_start2(reinterpret_cast<System21*>(engine::obj_class_by_index(19)), owner, ms);
}

// @gow2 002347b4  GOW1 message_post 0x1414b4: a message for an instance, queued for the end of the update; GOW2's
// trophy watch sees it after it is queued
void message_post2(ObjClass* sys, void* instance, const void* msg) {
    auto* s = reinterpret_cast<System21*>(sys);
    Queued21& q = s->queue[u16(s->queued)];
    q.target = static_cast<Instance*>(instance);
    std::memcpy(q.msg, msg, sizeof(q.msg));
    game::trophy_watch_message2(instance, msg);
    s->queued = u16(u16(s->queued) + 1);
}

}  // namespace gowc::engine
