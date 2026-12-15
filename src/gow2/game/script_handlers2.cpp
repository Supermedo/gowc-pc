// SuperMedo God of War Collection PC - decompiled GOW2: the level script object types (GOW1 game/script_handlers.cpp):
// their factories 0x39bbd4..0x39c4b4, vtables 0x511038..0x511290 and the parameter reads that differ from GOW1's.
// The base, the parameter reads and seven inits are shared (src/engine/game/script_params.cpp). GOW2 has no type
// like GOW1's 0x4d11a0; its vtables are GOW1's from 0x4d1038 on, 0x28 later, without that one. The base object is
// 0xa0 bytes (script_entities.h), so each type is 8 bytes smaller than GOW1's but for 0x5111a0 (two more parameters).
#include "gow1/render/video.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/script_vm.h"
#include "gow1/core/trig.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/saved_level_obj.h"
#include "gow1/game/script_handlers.h"
#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"
#include "sdk/libc.h"

#include <bit>
#include <cctype>
#include <strings.h>
#include <utility>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
// (PC test aid: GOWC_WATCHARM=<text>: set once a fired object's name holds it; player2.cpp then
// hands the hero's place to gowc_watch_arm2, where an lldb breakpoint sets write watchpoints)
int g_gowc_watch_fired2 = 0;
extern gowc::u8 g_0058d7e0[0x14];   // the grapple points' rings (+0 and +0xc; n1 "grapples")
extern gowc::u8 g_0058cabc[];   // (not 16-aligned: no size) the visited records (0x7c bytes each; +0x74 their handlers)
extern gowc::be<gowc::u32> g_005752f8;   // set while a counted trigger fires from event 1
extern gowc::be<gowc::u32> g_005752fc;   // set while a counted trigger fires from event 6
extern gowc::be<gowc::u32> g_00576834;   // the game is loading a save (counted triggers: their +0xc0 test)
extern gowc::be<gowc::u32> g_00576644;   // the current save slot record (+0x1c bit 4: in use, +0x14 its data)
extern gowc::be<gowc::u32> g_005761f4;
extern gowc::be<gowc::u32> g_00577e5c;   // nonzero: counted triggers' enemies are not made again (0x26db8)
extern gowc::be<gowc::u32> g_005752dc;   // 1 while a spawn runs (GOW1 g_script_entity_lists._f8)
extern gowc::u8 g_00543398[0xa4];   // +0x58 the id a respawned enemy gets (-1), +0x60 "CRT_<name>", +0x80 "go<name>"
extern gowc::be<gowc::u32> g_00577968;   // the player (+4 its creature)
extern gowc::be<gowc::u32> g_00572178;   // the object whose code runs (GOW1 ScriptVariables::eval_obj)
extern gowc::be<gowc::s32> g_005708ec;   // the parameter an init reads next (GOW1 ScriptVariables::param_index)
extern gowc::u8 g_0057524c[0x5c];        // list heads: +0 the objects waiting for their level (GOW1 list_5394f8),
                                         //   +0x28 the polled objects (GOW1 list_539518)
extern gowc::be<gowc::u32> g_00575248;   // the waiting objects' node pool (GOW1 pools[13])
extern gowc::be<gowc::u32> g_005752b8;   // the polled objects' node pool (GOW1 pool_c4)
extern gowc::u8 g_005751c0[0x8c];        // +4 the entity ids a listener of a negative id takes, +0x24 their count
extern gowc::be<gowc::u32> g_007eec74[];   // the child-list slot of each class
extern gowc::be<gowc::u32> g_00577518;     // the object handle table
extern gowc::be<gowc::f32> g_00575268;   // the script time (GOW1 .time)
extern gowc::u8 g_00575300[0x14];        // +8 the flow prompt's name hashed (byte), +0x10 that hash
extern gowc::be<gowc::u32> g_00575314;   // the flow prompt is the player's own (GOW1 none)
extern gowc::u8 g_0056bc90[0x30];        // a constants block (+0x28 the default re-arm time)
extern gowc::u8 g_005752e8[0x18];        // +0x10 the script time restarts (no trigger delays), +0x14 delays at least 0.1 s
// not decompiled yet (GOW2): the types' messages (slot 0x10), runs (0x14) and actions (0x18)

extern gowc::be<gowc::u32> g_005752d4;   // messages sent by scripts this frame (nonzero: no checkpoint saves)
}
extern int g_ptdbg2;   // (PC test aid, b192: coll_level.cpp prints point-query candidates)
#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
#else
#include <execinfo.h>
static inline unsigned short RtlCaptureStackBackTrace(unsigned long, unsigned long max_n, void** bt, unsigned long*) {
    int n = ::backtrace(bt, int(max_n));
    return n > 0 ? static_cast<unsigned short>(n) : 0;
}
#endif
namespace gowc::engine {
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void anim_player_seek2(void* anim, f32 time);   // 0x20e36c (class3_track2.cpp)
f32 anim_player_length2(void* anim);             // 0x20ea10 (class3_track2.cpp)
void coll_dump_near2(f32 x, f32 z, f32 r);       // (PC test aid, coll_level.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);        // 0x24be88 (class3_track2.cpp; b192 clip print)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32, s32 a, s32 b);   // 0x20f384 (model2.cpp)
void* find_named(const char* name);              // 0x2b27b4 (class_loader.cpp)
void c26_obj_stop2(u8* o);                        // 0x2a4280 (c26_server2.cpp)
void c26_obj_stop_loops2(void* emitter);          // 0x2a3540 (c26_server2.cpp)
u32 name_hash_or0(const char* name);   // 0x232dc0 (named_find.cpp) 0 for a null name
void instance_cache_prefill_named2(const char* name, s32 count);   // 0x24eb9c (instance2.cpp)
}
namespace gowc::game {
s32 script_entity_index2(u32 instance);   // 0x21200 (vslots_b173.cpp)
void* find_named_or0_2(u32 name, u8* level);   // 0x19ec0 (act_level_obj2.cpp)
void script_group_reclaim2(u32 level);   // 0x1a1d4 (scr_entities2.cpp)
void saved_delay_keep2(f32 time, LevelScriptObj* h, u32 a, u32 b);   // 0x19824 (records_save2.cpp)
void hud_slot_set2(u32 slot, s32 v);   // 0xb3e38 (player_hud2.cpp)
engine::Instance* script_spawn2(void* spawner, const engine::Mat4* xform, u32 hash, u32 id, s32 make_entity,
                                s32 behaviour_count, const SpawnBehaviour* behaviours, u32 level, s32 in_zone);   // 0x26304
void script_timer_add2(u32 obj, u32 e, f32 time);                  // 0x191ec (script_frame2.cpp)
void trophy_watch_trigger2(const char* object, const char* trigger);   // 0x148d48 (trophy_watch2.cpp)
u32 handler_instance_kept2(LevelScriptObj* o);                        // 0x19e74 (script_vars.cpp)
void level_data_message2(LevelScriptObj* o, void*, s32 what);         // 0x1d63c (script_vars.cpp)
void global_data_message2(LevelScriptObj* o, void*, s32 what);        // 0x1d89c (script_vars.cpp)
s32 game_level_links_count2(u32 game);                                // 0x2f9c8 (level_queue2.cpp)
u32 game_level_link2(u32 game, s32 n, be<u32>* level, be<u32>* kind); // 0x2fa3c (level_queue2.cpp)
engine::Instance* counted_enemy_respawn2(LevelScriptObj* o, const char* name, s32 n);   // 0x26ae0 (below)
void counted_enemies_respawn2(LevelScriptObj* o);                     // 0x26db8 (below)

// @gow2 00023a58  GOW1 trigger_rearm 0x22b98: the re-arm time (+0x70; a negative one: the default)
f32 trigger_rearm2(LevelScriptObj* o) {
    ScriptParam& p = o->base[0];
    if (s32(p.code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), engine::kScriptFloat);
    }
    const f32 t = std::bit_cast<f32>(u32(p.value));
    if (t >= 0.0f) return t;
    return f32(*reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28));
}

// @gow2 00023120  GOW1 trigger_delay 0x21498: the delay before its run (+0x78)
f32 trigger_delay2(LevelScriptObj* o) {
    ScriptParam& p = o->base[1];
    if (s32(p.code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), engine::kScriptFloat);
    }
    return std::bit_cast<f32>(u32(p.value));
}

// (PC test aid fix) the enabled slot for a log line without its side effect. The spawn type's
// enabled_counted (k_vt_511128) counts each yes at +0xf0, so the [fire] / [keep] lines that asked it used up a spawn:
// a spawner with a count of 2 looked full after one spawn and its respawn was blocked (Isle20's skellies360 then
// made 5 of its 10 skeletons and skellies360-dieWin360 never opened the gate). The count is put back after asking.
u32 enabled_for_log(LevelScriptObj* o) {
    auto& count = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xf0);
    const u32 was = count;
    const u32 r = o->vt->enabled(o);
    if (o->vt->enabled == enabled_counted) count = was;
    return r;
}

// @gow2 00023e44  GOW1 trigger_blocked 0x22f84: 1 it may not fire now (disabled, or not re-armed); else it notes the
// time and gives 0
u32 trigger_blocked2(LevelScriptObj* o, void*) {
    static const char* force = std::getenv("GOWC_FORCE_TRIGGER");   // (PC test aid: this trigger counts as enabled)
    if (static const char* kl = std::getenv("GOWC_KEEPLOG"); kl && std::strstr(o->name.get(), kl))   // (PC test aid, b185)
        std::fprintf(stderr, "[keep] check %s enabled %u fired %.2f rearm %.2f now %.2f\n", o->name.get(), enabled_for_log(o),
                     f32(o->fired_at), trigger_rearm2(o), f32(g_00575268));
    if (o->vt->enabled(o) != 0 || (force && std::strcmp(o->name.get(), force) == 0)) {
        const f32 at = f32(o->fired_at) + trigger_rearm2(o);
        if (at <= f32(g_00575268)) {
            o->fired_at = f32(g_00575268);
            return 0;
        }
    }
    return 1;
}

// @gow2 00023ef4  GOW1 trigger_fire 0x23034: fired: its run after the delay (none while the script time restarts;
// at least 0.1 s while 0x5752fc is set); "ForceSleepWake-WakeTop" sets 0x575300; the trophy watch is told the
// entity's instance (its definition's name) fired it
void trigger_fire2(LevelScriptObj* o, void* from) {
    if (static const char* wa = std::getenv("GOWC_WATCHARM"); wa && std::strstr(o->name.get(), wa)) g_gowc_watch_fired2 = 1;
    if (static const char* fl = std::getenv("GOWC_FIRELOG"); fl && std::strstr(o->name.get(), fl))   // (PC test aid)
        std::fprintf(stderr, "[fire] %s%s at %.2f\n", o->name.get(), (enabled_for_log(o) || (std::getenv("GOWC_FORCE_TRIGGER") && !std::strcmp(o->name.get(), std::getenv("GOWC_FORCE_TRIGGER")))) ? "" : " (disabled)", f32(g_00575268));
    if (static const char* fb = std::getenv("GOWC_FIREBT"); fb && std::strstr(o->name.get(), fb)) {   // (n1 test aid: who fired it)
        void* bt[16];
        const unsigned short n = RtlCaptureStackBackTrace(0, 16, bt, nullptr);
        std::fprintf(stderr, "[firebt] %s from %08x:", o->name.get(), addr_of(from));
        for (unsigned short i = 0; i < n; i++) std::fprintf(stderr, " %p", bt[i]);
        std::fprintf(stderr, "\n");
    }
    if (trigger_blocked2(o, from)) return;
    f32 d = trigger_delay2(o);
    if (*reinterpret_cast<const be<u32>*>(g_005752e8 + 0x10) != 0u) {
        d = 0.0f;
    } else if (*reinterpret_cast<const be<u32>*>(g_005752e8 + 0x14) != 0u && !(d > 0.1f)) {
        d = 0.1f;
    }
    if (std::strcmp(o->name.get(), "ForceSleepWake-WakeTop") == 0) g_00575300[0] = 1;
    script_timer_add2(addr_of(o), addr_of(from), d + f32(g_00575268));
    if (!from) return;
    if (const u32 in = *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(from) + 0x18)) {
        trophy_watch_trigger2(ptr<const char>(*ptr<be<u32>>(in + 0x1c) + 8), o->name.get());
    }
}

// @gow2 00024f74 @gow2 00025038 @gow2 0002503c @gow2 00025040 @gow2 00025044 @gow2 00025048 (the run of 0x5111f0 .. 0x511290: 0x25038 / 0x2503c / 0x25040 / 0x25044 / 0x25048 branch here; GOW1
// handler_links_fire)  each handler the object links to (its halfwords at +0x54, ids in its level record's handler
// array +0x74) that is there is fired for the entity
void handler_links_fire2(LevelScriptObj* o, ScriptEntity* e) {
    for (s32 i = 0; i < s32(u16(o->link_count)); ++i) {
        const u32 id = u16(o->links.get()[i]);
        u8* rec = g_0058cabc + 0x7c * s32(s16(o->record));
        const u32 h = u32(ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(rec + 0x74)))[id]);
        if (h) trigger_fire2(ptr<LevelScriptObj>(h), e);
    }
}

// @gow2 00023ba4 @gow2 00023ad8 @gow2 00023c70  GOW1 trigger_message 0x22c18: 7 keeps its last firing time (when it
// re-arms), 8 gets it back
void trigger_keep_message2(LevelScriptObj* o, void* from, s32 what) {
    if (what == 7) {
        if (f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return;
    }
    if (what == 8) o->fired_at = *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(from) + 0xc);
}

// @gow2 00023d3c  GOW1 trigger_message_e7c 0x22e7c: 0: a mode-1 trigger sets its instance's +0xf0 (u16) to 2; 7 keeps
// its last firing time, 8 gets it back
void trigger_message_e7c2(LevelScriptObj* o, void* from, s32 what) {
    if (what == 0) {
        if (u16(o->rec_4c) == 1) *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(o->instance.get()) + 0xf0) = 2;
        return;
    }
    if (what == 7) {
        if (f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return;
    }
    if (what == 8) o->fired_at = *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(from) + 0xc);
}
}  // namespace gowc::game


namespace gowc::game {

void act_level_obj2(LevelScriptObj* o, engine::Instance* in, ScriptEntity* e);   // 0x2bab8 act_level_obj2.cpp
void act_spawn_enemy2(LevelScriptObj* o, engine::Instance* in, ScriptEntity* e); // 0x2ca34 act_level_obj2.cpp
be<s32>& script_param_index() { return g_005708ec; }

// @gow2 00014d9c  (GOW1 entity_names_handler 0x159a4) one of the entity's 12 (instance +0x30, id +0x60) pairs names
// the handler (its instance, its +0x4a)
bool entity_names_handler2(const void* e, const LevelScriptObj* o) {
    const u8* b = static_cast<const u8*>(e);
    const u32 in = addr_of(o->instance.get());
    for (u32 i = 0; i < 12; ++i)
        if (u32(*reinterpret_cast<const be<u32>*>(b + 0x30 + i * 4)) == in &&
            s16(u16(*reinterpret_cast<const be<u16>*>(b + 0x60 + i * 2))) == s16(u16(o->rec_4a)))
            return true;
    return false;
}
bep<ScriptObj>& script_eval_obj() { return *reinterpret_cast<bep<ScriptObj>*>(&g_00572178); }

namespace {

using engine::kScriptBool;
using engine::kScriptFloat;
using engine::kScriptInt;
using engine::kScriptString;

using Init = void (*)(LevelScriptObj*, const be<u16>*, u32);
using Message = void (*)(LevelScriptObj*, void*, s32);
using Run = void (*)(LevelScriptObj*, ScriptEntity*);
using Act = void (*)(LevelScriptObj*, engine::Instance*, ScriptEntity*);

ScriptParam* params(LevelScriptObj* o) { return reinterpret_cast<ScriptParam*>(o + 1); }

ListHead* waiting_list() { return reinterpret_cast<ListHead*>(g_0057524c); }
ListHead* polled_list() { return reinterpret_cast<ListHead*>(g_0057524c + 0x28); }

// a polled object's node
struct PollNode {
    ListHead link;              // 0x00
    bep<LevelScriptObj> value;  // 0x08
};
GOWC_SIZE(PollNode, 0xc);

}  // namespace

// @gow2 00019444  GOW1 pending_add 0x19ca0: the object into the list waiting for its level, before the first one of a
// higher priority (0x7fffffff: at the end)
void pending_add2(LevelScriptObj* o, s32 priority) {
    auto* p = static_cast<PendingObj*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575248))));
    p->link.prev = nullptr;
    p->link.next = nullptr;
    p->obj = reinterpret_cast<ScriptObj*>(o);
    p->priority = priority;
    ListHead* list = waiting_list();
    ListHead* at = list;
    if (priority != 0x7fffffff) {
        for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
            if (priority < s32(reinterpret_cast<PendingObj*>(n)->priority)) {
                at = n;
                break;
            }
        }
    }
    ListHead* prev = at->prev.get();
    p->link.next = at;
    at->prev = &p->link;
    p->link.prev = prev;
    prev->next = &p->link;
}

// @gow2 0001d180  GOW1 polled_message 0x1c844: polled every frame once its level is in (made: at the end of the
// waiting ones); out of the list when dropped (6, from no one)
void polled_message2(LevelScriptObj* o, void* from, s32 what) {
    ListHead* list = polled_list();
    if (what == 0) {
        auto* v = static_cast<PollNode*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_005752b8))));
        v->link.prev = nullptr;   // (the PS3 stores `what` here first)
        v->value = o;
        ListHead* last = list->prev.get();
        v->link.next = list;
        v->link.prev = last;
        list->prev = &v->link;
        last->next = &v->link;
        pending_add2(o, 0x7fffffff);
        return;
    }
    if (what != 6 || from) return;
    for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
        auto* v = reinterpret_cast<PollNode*>(n);
        if (v->value.get() != o) continue;
        ListHead* next = n->next.get();
        ListHead* prev = n->prev.get();
        prev->next = next;
        next->prev = prev;
        n->next = nullptr;
        n->prev = nullptr;
        mem::pool_free(ptr<mem::Pool>(u32(g_005752b8)), v);
        return;
    }
}

namespace {
// a polled object's node appended to the list at `list` (pool 0x5752b8)
void poll_add2(ListHead* list, LevelScriptObj* o, s32 what) {
    auto* v = static_cast<PollNode*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_005752b8))));
    v->link.prev = reinterpret_cast<ListHead*>(static_cast<std::uintptr_t>(u32(what)));   // (overwritten below)
    v->value = o;
    ListHead* last = list->prev.get();
    v->link.next = list;
    v->link.prev = last;
    list->prev = &v->link;
    last->next = &v->link;
}
void poll_remove2(ListHead* list, LevelScriptObj* o) {
    for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
        auto* v = reinterpret_cast<PollNode*>(n);
        if (v->value.get() != o) continue;
        ListHead* next = n->next.get();
        ListHead* prev = n->prev.get();
        prev->next = next;
        next->prev = prev;
        n->next = nullptr;
        n->prev = nullptr;
        mem::pool_free(ptr<mem::Pool>(u32(g_005752b8)), v);
        return;
    }
}
}  // namespace

// @gow2 0001db04  GOW1 script_listener_id 0x1d3b8 + listener_matches: the listener takes this entity id; its id
// parameter (+0x98) evaluated when it is an expression: 0 any, a positive id that one, a negative one any of the
// ids in the table at 0x5751c4
s32 listener_takes2(u32 obj, u32 id) {
    auto* o = ptr<LevelScriptObj>(obj);
    ScriptParam& p = o->base[5];
    if (s32(p.code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kScriptInt);
    }
    const s32 want = s32(u32(p.value));
    if (want == 0 || want == s32(id)) return 1;
    if (want > 0) return 0;
    const s32 n = *reinterpret_cast<const be<s32>*>(g_005751c0 + 0x24);
    const auto* ids = reinterpret_cast<const be<s32>*>(g_005751c0 + 4);
    for (s32 i = 0; i < n; ++i)
        if (s32(ids[i]) == s32(id)) return 1;
    return 0;
}

u32 script_group_list2(s32 i);   // 0xf3fd4 (script_vars.cpp)
void instance_set_alpha2(f32 alpha, engine::Instance* in);  // 0x1808c (script_frame2.cpp)
void instance_fade2(f32 time, f32 to, engine::Instance* in);  // 0x17a10 (script_frame2.cpp)

// @gow2 00017a94  (GOW1 instance_set_save_mode 0x18808) an instance's save mode (+0xf0): 1 flag 0x400, 2 flag 0x800,
// else neither
void instance_set_save_mode2(engine::Instance* in, s32 mode) {
    auto& fl = *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(in) + 0xf0);
    const u16 f = u16(u16(fl) & ~0xc00u);
    fl = f;
    if (mode == 1) fl = u16(f | 0x400);
    else if (mode == 2) fl = u16(f | 0x800);
}

// @gow2 00017acc  (GOW1 handler_instance_keep 0x18840) the instance kept in its level's record (save mode 1); a
// handler given: only its own instance (+0x5c)
void handler_instance_keep2(LevelScriptObj* o, engine::Instance* in) {
    if (o != nullptr && o->instance.get() != in) return;
    instance_set_save_mode2(in, 1);
}

// @gow2 0001eac0  (GOW1 act_sound_mode 0x1d8d4) the sound emitter (class slot 21) of an instance on the trigger's
// joint (+0x44) or one of its parents started in a mode: the instance kept; the actor's own emitter (its first live
// handle's object +0x1a4) skipped; else (as on the PS3) the last emitter looked at; activated when it is not; its
// parameter (+0xa0 code / +0xa4 value, an int) 0..4: 0 stops every voice, otherwise the looping ones; then the mode
// (+0x94; set again to the same nonzero mode its +0xcc is cleared)
void act_sound_mode2(LevelScriptObj* o, engine::Instance* in, ScriptEntity*) {
    if (!in) return;
    handler_instance_keep2(o, in);
    u8* ib = reinterpret_cast<u8*>(in);
    u32 handle = 0;
    if (const u32 ring = *ptr<be<u32>>(addr_of(in) + 0xf4)) {
        for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n))
            if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0) {
                handle = *ptr<be<u32>>(n + 8);
                break;
            }
    }
    u32 skip = 0;
    if ((handle & 0xe0000000u) == 0) {
        const u32 e = u32(g_00577518) + 8 + (handle & 0x1ff) * 12;
        if (u32(*ptr<be<u32>>(e)) == handle)
            if (const u32 actor = *ptr<be<u32>>(e + 8)) skip = *ptr<be<u32>>(actor + 0x1a4);
    }
    u32 link = *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[21]) * 4);
    if (!link) return;
    u32 c = 0, found = 0;
    for (; link; link = *ptr<be<u32>>(link)) {
        c = link - 0x14;
        if (c == skip) continue;
        s16 j = s16(u16(*ptr<be<u16>>(c + 0x60)));
        if (j < 0) continue;
        const u32 joints = *ptr<be<u32>>(u32(*ptr<be<u32>>(addr_of(ib) + 0xfc)) + 0x5c);
        bool hit = false;
        for (; j >= 0; j = s16(u16(*ptr<be<u16>>(joints + u32(s32(j)) * 16 + 8))))
            if (s32(u16(o->joint)) == s32(j)) {
                hit = true;
                break;
            }
        if (hit) {
            found = c;
            break;
        }
    }
    if (!found) found = c;   // (the last one looked at)
    if (!found) return;
    auto* fo = ptr<engine::ObjHdr>(found);
    if (!(u16(fo->state) & engine::kObjStateActive)) {
        engine::ObjClass* cls = engine::obj_class_of(fo);
        cls->vt->activate(cls, fo);
    }
    u8* ob = reinterpret_cast<u8*>(o);
    auto& code = *reinterpret_cast<be<s32>*>(ob + 0xa0);
    auto& val = *reinterpret_cast<be<u32>*>(ob + 0xa4);
    if (s32(code) != -1) {
        g_00572178 = addr_of(o);
        auto* base = reinterpret_cast<be<u32>*>(ob + 0x60);
        val = engine::script_eval(base, u32(*base) + u32(s32(code)), engine::kScriptInt);
    }
    const u32 m = val;
    if (m > 4) return;
    if (m == 0)
        engine::c26_obj_stop2(ptr<u8>(found));
    else
        engine::c26_obj_stop_loops2(ptr<void>(found));
    // (0x2a361c, GOW1 c26_obj_set_mode)
    u8* em = ptr<u8>(found);
    if (u32(*reinterpret_cast<be<u32>*>(em + 0x94)) == m && m != 0) *reinterpret_cast<be<u16>*>(em + 0xcc) = 0;
    *reinterpret_cast<be<u32>*>(em + 0x94) = m;
}

// @gow2 0001e924  (GOW1 instance_children_switch 0x1d21c) the instance's children of class `cls` switched: mode 1
// on (activated), 2 off (deactivated), 3 each to the other state; class 0x10's children (GOW1 0x11) only of kind
// `kind` (their +0x44 object's slot 2; GOW1 +0x48)
void instance_children_switch2(engine::Instance* in, u32 mode, u32 cls, u32 kind) {
    if (mode == 0) return;
    u32 link = *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[cls]) * 4);
    for (; link != 0; link = *ptr<be<u32>>(link)) {
        u8* c = ptr<u8>(link - 0x14);
        if (cls == 0x10) {
            u8* k = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(c + 0x44)));
            if (engine::vcall<u32>(reinterpret_cast<engine::Obj*>(k), 2) != kind) continue;
        }
        engine::ObjClass* m = engine::obj_class_by_index(*reinterpret_cast<be<u16>*>(c + 2));
        auto* h = reinterpret_cast<engine::ObjHdr*>(c);
        if (!(u16(*reinterpret_cast<be<u16>*>(c + 4)) & 4)) {
            if (mode == 1 || mode == 3) m->vt->activate(m, h);
        } else if (mode - 2 <= 1) {
            m->vt->deactivate(m, h);
        }
    }
}

namespace {
// each entity of every active group (a group's level +8: its state, bit 4 active; its entities from +0x14) whose
// instance (+0x18) is active (state +4 bit 4)
template <class F> void each_active_entity2(F&& f) {
    for (s32 i = 0;; ++i) {
        const u32 head = script_group_list2(i);
        if (head == 0) return;
        for (u32 g = *ptr<be<u32>>(head); g != head; g = *ptr<be<u32>>(g)) {
            const u32 lvl = *ptr<be<u32>>(g + 8);
            if (lvl == 0 || !(u16(*ptr<be<u16>>(lvl + 8)) & 4)) continue;
            const u32 eh = g + 0x14;
            for (u32 e = *ptr<be<u32>>(eh); e != eh; e = *ptr<be<u32>>(e)) {
                const u32 in = *ptr<be<u32>>(e + 0x18);
                if (in == 0 || !(u16(*ptr<be<u16>>(in + 4)) & 4)) continue;
                f(ptr<ScriptEntity>(e), ptr<engine::Instance>(in));
            }
        }
    }
}
}  // namespace

void script_instance_callback2(engine::Instance* in, u32 event, u32 arg);   // 0x205dc (script_spawn2.cpp)
u32 script_instance_remove2(engine::Instance* in);   // 0x207d0 (script_spawn2.cpp)
void script_event_queue2(u32 event, u32 arg, u32 a, u32 b);   // 0x1959c (script_frame2.cpp)

// @gow2 0001dc00 @gow2 0001df38 @gow2 0001df3c @gow2 0001df40  (GOW1 run_d590 0x1d590) a trigger's run: its action by
// how it picks entities (+0x4c): 1 on its own instance (no entity), 2 on the entity that fired it (with an instance,
// when the listener takes its id), 3 on every active entity the listener takes, 4 on those that also name it
void run_by_target2(LevelScriptObj* o, ScriptEntity* e) {
    switch (u16(o->rec_4c)) {
    case 1:
        o->vt->act(o, o->instance.get(), nullptr);
        return;
    case 2:
        if (e == nullptr || !e->instance) return;
        if (!listener_takes2(addr_of(o), u16(e->id))) return;
        o->vt->act(o, e->instance.get(), e);
        return;
    case 3:
        each_active_entity2([&](ScriptEntity* x, engine::Instance* in) {
            if (listener_takes2(addr_of(o), u16(x->id))) o->vt->act(o, in, x);
        });
        return;
    case 4:
        each_active_entity2([&](ScriptEntity* x, engine::Instance* in) {
            if (entity_names_handler2(x, o) && listener_takes2(addr_of(o), u16(x->id))) o->vt->act(o, in, x);
        });
        return;
    default:
        return;
    }
}

namespace {
// a parameter of the type's own (from +0xa0) evaluated as `kind` (when it is code) and its value
u32 param_value2(LevelScriptObj* o, u32 i, u32 kind) {
    ScriptParam& p = params(o)[i];
    if (s32(p.code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}

// @gow2 0001dfec  (GOW1 run_event 0x1eaac) type 0x511178's run: picking mode 5 queues its event (+0xa0, int) with two
// values (+0xa8, +0xb0) for the scripts; the other modes run as every trigger does
void run_event2(LevelScriptObj* o, ScriptEntity* e) {
    if (u16(o->rec_4c) != 5) {
        run_by_target2(o, e);
        return;
    }
    const u32 event = param_value2(o, 0, kScriptInt);
    const u32 arg = param_value2(o, 1, kScriptInt);
    const u32 a = param_value2(o, 2, kScriptInt);
    script_event_queue2(event, arg, a, 0);
}

// @gow2 0002099c  (GOW1 act_message 0x205fc) type 0x511178's act: a message to the instance (class 0x13 post): its type
// (+0xa0, only a positive one), two values (+0xa8, +0xb0), this object and its record (+0x5c); counted (0x5752d4).
// Type 0x3f0 on a script instance with no class 0x14 children removes it at once instead
void act_message2(LevelScriptObj* o, engine::Instance* in, ScriptEntity*) {
    if (!in) return;
    const s32 type = s32(param_value2(o, 0, kScriptInt));
    if (type <= 0) return;
    const u32 a = param_value2(o, 1, kScriptInt);
    const u32 b = param_value2(o, 2, kScriptInt);
    if (type == 0x3f0 && *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[0x14]) * 4) == 0u &&
        engine::instance_get_callback(in, nullptr) == script_instance_callback2) {
        script_instance_remove2(in);
        return;
    }
    struct {
        be<u16> type;          // 0x00
        u8 _02[2];
        be<u32> a;             // 0x04
        be<u32> b;             // 0x08
        be<u32> from;          // 0x0c
        be<u32> from_record;   // 0x10
    } msg;
    msg.type = u16(type);
    msg.a = a;
    msg.b = b;
    msg.from = addr_of(o);
    msg.from_record = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x5c);
    if (std::getenv("GOWC_MSGLOG")) {   // (PC test aid: who a message object posts to)
        const u32 d = u32(*ptr<be<u32>>(addr_of(in) + 0x1c));
        std::fprintf(stderr, "[msg] %s -> %08x [%s] type %x a %x b %x\n", o->name.get(), addr_of(in),
                     d ? ptr<const char>(d + 8) : "?", u32(type), a, b);
    }
    engine::message_post2(engine::obj_class_by_index(0x13), in, &msg);
    g_005752d4 = u32(g_005752d4) + 1;
}
}  // namespace

// @gow2 0002504c  (GOW1 act_parts 0x23ebc) the "parts" act (type 0x5111a0): the instance kept, its child objects by
// class switched (each parameter a mode: 1 on, 2 off, 3 toggle; GOW2's classes renumbered and two more kinds of
// class 0x10), its parts' alpha (+0xe0) set at once or faded over +0xf8 seconds, and the trigger joint's model flag
// (+0xf0: 1 on, 2 off, 3 toggle)
void act_parts2(LevelScriptObj* o, engine::Instance* in, ScriptEntity* e) {
    (void)e;
    if (in == nullptr) return;
    handler_instance_keep2(o, in);
    // (PC test aid, b190: GOWC_FIRELOG names the parts act; its switch values and the instance's child counts)
    if (static const char* fl = std::getenv("GOWC_FIRELOG"); fl && std::strstr(o->name.get(), fl)) {
        std::fprintf(stderr, "[parts] %s in %08x vals", o->name.get(), addr_of(in));
        for (u32 i = 0; i < 13; ++i) std::fprintf(stderr, " %x", param_value2(o, i, i == 8 || i == 11 ? kScriptFloat : kScriptInt));
        std::fprintf(stderr, " kids");
        for (u32 c : {0x17u, 0xfu, 0x19u, 0x20u, 0x10u, 0x15u, 0x14u, 4u, 3u}) {
            u32 n = 0, on = 0;
            for (u32 l = *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[c]) * 4); l; l = *ptr<be<u32>>(l)) {
                ++n;
                if (u16(*ptr<be<u16>>(l - 0x14 + 4)) & 4) ++on;
            }
            if (n) std::fprintf(stderr, " %x:%u/%u", c, on, n);
        }
        std::fprintf(stderr, "\n");
    }
    u32 m = param_value2(o, 0, kScriptInt);   // 0xa0
    instance_children_switch2(in, m, 0x17, 0);
    instance_children_switch2(in, m, 0xf, 0);
    instance_children_switch2(in, param_value2(o, 1, kScriptInt), 0x19, 0);   // 0xa8
    instance_children_switch2(in, param_value2(o, 2, kScriptInt), 0x20, 0);   // 0xb0
    instance_children_switch2(in, param_value2(o, 3, kScriptInt), 0x10, 0);   // 0xb8
    instance_children_switch2(in, param_value2(o, 4, kScriptInt), 0x10, 2);   // 0xc0
    instance_children_switch2(in, param_value2(o, 5, kScriptInt), 0x10, 1);   // 0xc8
    instance_children_switch2(in, param_value2(o, 6, kScriptInt), 0x10, 3);   // 0xd0
    instance_children_switch2(in, param_value2(o, 12, kScriptInt), 0x10, 5);  // 0x100
    instance_children_switch2(in, param_value2(o, 7, kScriptInt), 0x15, 0);   // 0xd8
    m = param_value2(o, 9, kScriptInt);   // 0xe8
    instance_children_switch2(in, m, 0x14, 0);
    instance_children_switch2(in, m, 4, 0);
    if (static const char* fl = std::getenv("GOWC_FIRELOG"); fl && std::strstr(o->name.get(), fl)) {   // (b190 aid)
        std::fprintf(stderr, "[parts] %s after", o->name.get());
        for (u32 c : {0x17u, 0xfu, 0x19u, 0x20u, 0x10u, 0x15u, 0x14u, 4u, 3u}) {
            u32 n = 0, on = 0;
            for (u32 l = *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[c]) * 4); l; l = *ptr<be<u32>>(l)) {
                ++n;
                if (u16(*ptr<be<u16>>(l - 0x14 + 4)) & 4) ++on;
                if (c == 0x10) std::fprintf(stderr, " [c16 %08x]", l - 0x14);
            }
            if (n) std::fprintf(stderr, " %x:%u/%u", c, on, n);
        }
        std::fprintf(stderr, "\n");
    }
    const f32 alpha = std::bit_cast<f32>(param_value2(o, 8, kScriptFloat));   // 0xe0
    const f32 fade = std::bit_cast<f32>(param_value2(o, 11, kScriptFloat));   // 0xf8
    if (fade <= 0.0f) instance_set_alpha2(alpha, in);
    else instance_fade2(fade, alpha, in);
    const u32 j = param_value2(o, 10, kScriptInt);   // 0xf0
    if (j == 0) return;
    u8* md = ptr<u8>(u32(*ptr<be<u32>>(addr_of(in) + 0xfc)));
    const u32 flags = *reinterpret_cast<be<u32>*>(md + 0x58);
    if (flags == 0) return;
    auto& w = *ptr<be<u32>>(flags + u32(u16(o->joint)) * 4);
    if (j == 3) w = u32(w) == 0 ? 1u : 0u;
    else w = j == 1 ? 1u : 0u;
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    *reinterpret_cast<be<u64>*>(md + 0x40) = 0;
}

// @gow2 00024340  GOW1 trigger_message_flow 0x231a4: the game flow trigger (polled on list +0x40); event 2 from its
// entity with its condition (+0xb0) true, enabled and re-armed shows the "PB_R1BtnStatic" prompt; events 4 / 6 (from
// an entity) with the condition clear it; 7 keeps its last firing time, 8 gets it back; event 5 fires it by mode
// (2 an entity naming it, 3 an entity from its instance, 1 any)
void trigger_message_flow2(LevelScriptObj* o, void* from, s32 what) {
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x40);
    auto* e = static_cast<u8*>(from);
    const u32 id = e ? u32(*reinterpret_cast<const be<u16>*>(e + 0x22)) : 0;
    ScriptParam& cond = params(o)[2];
    auto cond_true = [&] {
        if (s32(cond.code) != -1) {
            script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
            cond.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(cond.code)), kScriptInt);
        }
        return u32(cond.value) != 0;
    };
    switch (what) {
    case 0:
        poll_add2(list, o, what);
        return;
    case 2: {
        if (!listener_takes2(addr_of(o), id) || !cond_true()) return;
        if (o->vt->enabled(o) == 0) return;
        if (f32(o->fired_at) + trigger_rearm2(o) > f32(g_00575268)) return;
        if (g_00575300[8] == 0) {
            *reinterpret_cast<be<u32>*>(g_00575300 + 0x10) = engine::name_hash("PB_R1BtnStatic", 0);
            g_00575300[8] = 1;
        }
        hud_slot_set2(1, s32(u32(*reinterpret_cast<const be<u32>*>(g_00575300 + 0x10))));
        const f32 rearm = trigger_rearm2(o);
        g_00575314 = rearm == f32(*reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28)) ? 1u : 0u;
        return;
    }
    case 6:
        if (!e) {
            poll_remove2(list, o);
            return;
        }
        [[fallthrough]];
    case 4:
        if (!listener_takes2(addr_of(o), id) || !cond_true()) return;
        hud_slot_set2(1, 0);
        g_00575314 = 0;
        return;
    case 5:
        switch (u16(o->rec_4c)) {
        case 1:
            if (listener_takes2(addr_of(o), id)) trigger_fire2(o, e);
            return;
        case 2:
            if (e && entity_names_handler2(e, o) && listener_takes2(addr_of(o), id)) trigger_fire2(o, e);
            return;
        case 3:
            if (!e) return;
            if (const u32 lvl = *reinterpret_cast<const be<u32>*>(e + 0x24)) {
                if (*ptr<be<u32>>(lvl + 0x5c) == addr_of(o->instance.get())) trigger_fire2(o, e);
            }
            return;
        default:
            return;
        }
    case 7:
        if (f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return;
    case 8:
        o->fired_at = *reinterpret_cast<const be<f32>*>(e + 0xc);
        return;
    default:
        return;
    }
}

namespace {
// 7 keeps the last firing time (when it re-arms), 8 gets it back; true when taken
bool keep_or_restore2(LevelScriptObj* o, void* from, s32 what) {
    if (what == 7) {
        if (f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return true;
    }
    if (what == 8) {
        o->fired_at = *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(from) + 0xc);
        return true;
    }
    return false;
}
}  // namespace

// @gow2 00024e6c  GOW1 trigger_message_on2 0x23ce4: fires on event 2 from an entity; 7 / 8 keep / restore
void trigger_message_on2_2(LevelScriptObj* o, void* from, s32 what) {
    if (from && what == 2) {
        trigger_fire2(o, from);
        return;
    }
    keep_or_restore2(o, from, what);
}

// @gow2 00024d64  GOW1 trigger_message_on4 0x23bdc: fires on event 4 from an entity; 7 / 8 keep / restore
void trigger_message_on4_2(LevelScriptObj* o, void* from, s32 what) {
    if (from && what == 4) {
        trigger_fire2(o, from);
        return;
    }
    keep_or_restore2(o, from, what);
}

// @gow2 0001f7f0  GOW1 handler_level_going 0x1f78c: the handler's world level is going (its +0x88 record's +8 bit 2)
u32 handler_level_going2(LevelScriptObj* o) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(o->instance.get())));
    return u16(*ptr<be<u16>>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88)) + 8)) & 2;
}

// @gow2 0002477c  GOW1 trigger_message_on6 0x235f4: polled (list 0x575284) unless mode 1; 7 / 8 keep / restore; 6 from
// no one: out of the list; on event 6 it fires by mode: 1 its level not going, 2 the entity came from its instance,
// 3 any entity, 4 an entity naming it
void trigger_message_on6_2(LevelScriptObj* o, void* from, s32 what) {
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x38);
    if (what == 0) {
        if (u16(o->rec_4c) != 1) poll_add2(list, o, what);
        return;
    }
    if (keep_or_restore2(o, from, what)) return;
    if (what == 6 && !from) {
        poll_remove2(list, o);
        return;
    }
    if (what != 6) return;
    auto* e = static_cast<u8*>(from);
    bool fire = false;
    switch (u16(o->rec_4c)) {
    case 1: fire = handler_level_going2(o) == 0; break;
    case 2:
        if (e) {
            if (const u32 lvl = *reinterpret_cast<const be<u32>*>(e + 0x24))
                fire = *ptr<be<u32>>(lvl + 0x5c) == addr_of(o->instance.get());
        }
        break;
    case 3: fire = e != nullptr; break;
    case 4: fire = e && entity_names_handler2(e, o); break;
    default: break;
    }
    if (fire) trigger_fire2(o, e);
}

namespace {
be<u32>& ow(LevelScriptObj* o, u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + off); }
// the object's condition at code offset `pc_off` (-1: none; its last value kept at pc_off + 4) evaluated as `kind`
u32 cond2(LevelScriptObj* o, u32 pc_off, u32 kind) {
    if (u32(ow(o, pc_off)) != 0xffffffffu) {
        g_00572178 = addr_of(o);
        ow(o, pc_off + 4) = engine::script_eval(&o->code, u32(o->code) + u32(ow(o, pc_off)), kind);
    }
    return ow(o, pc_off + 4);
}
void fire_flagged(LevelScriptObj* o, void* from, be<u32>& flag) {
    flag = 1u;
    trigger_fire2(o, from);
    flag = 0u;
}
u32 instance_level2(LevelScriptObj* o) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    return addr_of(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(o->instance.get())));
}
}  // namespace

// @gow2 0002403c  GOW1 trigger_message_counted11 0x28df8: 0 waits for every level (last); 1 with its instance kept
// fires when its condition (+0xe0) holds, else its level notes it; 6 from an entity fires when +0xe8 holds; 7 keeps
// its firing time when it re-arms or +0xd8 holds; 8 gets it back with its count (+0xf8)
void trigger_message_counted11_2(LevelScriptObj* o, void* from, s32 what) {
    if (what == 0) {
        pending_add2(o, 0x7fffffff);
        return;
    }
    if (what == 1) {
        if (!handler_instance_kept2(o)) {
            script_group_reclaim2(instance_level2(o));
            return;
        }
        if (cond2(o, 0xe0, 2)) fire_flagged(o, from, g_005752f8);
        return;
    }
    if (what == 6) {
        if (from && cond2(o, 0xe8, 2)) fire_flagged(o, from, g_005752fc);
        return;
    }
    if (what == 7) {
        if (!(f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) && !cond2(o, 0xd8, 1)) return;
        saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return;
    }
    if (what == 8) {
        auto* e = static_cast<const u8*>(from);
        o->fired_at = *reinterpret_cast<const be<f32>*>(e + 0xc);
        ow(o, 0xf8) = u32(*reinterpret_cast<const be<u16>*>(e + 0x12));
    }
}

// @gow2 00026ae0  (GOW2 only) a counted trigger's enemy made again while a save loads: "go<name>" with the "Enemy1"
// behaviour (creature "CRT_<name>", spawn move "BRA_Spawn"), at a random spot within 192 of the origin (y 1) but
// more than 32 from the hero, turned about y by atan2(-dz, dx) + pi/2 (scale 0x280); script id 0x4d2 + n (0x5433f0
// holds n meanwhile)
// @lib gow2 00372ad8 strcpy
engine::Instance* counted_enemy_respawn2(LevelScriptObj* o, const char* name, s32 n) {
    char* crt = reinterpret_cast<char*>(g_00543398 + 0x60);   // "CRT_"
    char* go = reinterpret_cast<char*>(g_00543398 + 0x80);    // "go"
    std::strcpy(crt + 4, name);
    std::strcpy(go + 2, name);
    u8 data[0x1c] = {};   // the Enemy1 behaviour's data (sp+0x88)
    *reinterpret_cast<be<u32>*>(data + 0x00) = engine::name_hash_or0(crt);
    *reinterpret_cast<be<u16>*>(data + 0x04) = 0;
    *reinterpret_cast<be<u16>*>(data + 0x06) = 0;
    *reinterpret_cast<be<u32>*>(data + 0x08) = engine::name_hash_or0("BRA_Spawn");
    *reinterpret_cast<be<u16>*>(data + 0x0c) = 1;
    *reinterpret_cast<be<u16>*>(data + 0x0e) = 0xffff;
    *reinterpret_cast<be<u32>*>(data + 0x10) = 0;
    *reinterpret_cast<be<u16>*>(data + 0x14) = 0xffff;
    data[0x16] = 0;
    data[0x17] = 0xff;
    data[0x18] = 1;
    SpawnBehaviour b[1];
    b[0].name = "Enemy1";
    b[0].data = data;
    // the hero's place: his creature's node, its world matrix when it hangs on a joint
    u8* node = ptr<u8>(u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(u32(g_00577968) + 4)) + 4)));
    const u8* m = node + 0x20;
    if (s16(u16(*reinterpret_cast<be<u16>*>(node + 0x60))) != -1) {
        if (u64(*reinterpret_cast<be<u64>*>(node + 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::WorldNode*>(node), engine::g_xform_stamp);
        m = node + 0x70;
    }
    const f32 hx = *reinterpret_cast<const be<f32>*>(m + 0x30);
    const f32 hz = *reinterpret_cast<const be<f32>*>(m + 0x38);
    f32 x, z, dx, dz;
    do {
        do {
            x = engine::rng_next(&engine::g_rng) * 384.0f - 192.0f;
            z = engine::rng_next(&engine::g_rng) * 384.0f - 192.0f;
        } while (x * x + z * z > 36864.0f);
        dz = z - hz;
        dx = x - hx;
    } while (!(dx * dx + dz * dz > 1024.0f));
    const f32 half = (math::atan2_xy(-dz, dx) + 1.5707964f) * 0.5f;
    const f32 c = math::sin_cos(half, 1);
    const f32 s = math::sin_cos(half, 0);
    *reinterpret_cast<be<s32>*>(g_00543398 + 0x58) = n;
    engine::Mat4 xform;
    place_unpack(x, 1.0f, z, &xform, 0x280, s8(s32(s * 0.0f * 127.0f)), s8(s32(s * 127.0f)),
                 s8(s32(s * 0.0f * 127.0f)), s8(s32(c * 127.0f)));
    engine::Instance* in = script_spawn2(o, &xform, engine::name_hash(go, 0), u32(n + 0x4d2), 0, 1, b, 0, 0);
    *reinterpret_cast<be<s32>*>(g_00543398 + 0x58) = -1;
    return in;
}

// @gow2 00026db8  (GOW2 only) a counted trigger's enemies made again while a save loads (unless 0x577e5c is set;
// 0x5752dc set meanwhile): for each of the game object's level links (name, count, number) the instance cache is
// filled with count "go<name>" (and "goCerpup00" for Cerbus00, "goOrders10" for Priest10); when the trigger's
// instance is kept, count enemies are made (0x26ae0 with the link's number). The first link takes the trigger's
// world level's class (slot 0x40, held until the end: the world class's slot 0x44); a trigger whose instance is
// not kept has its level's script groups reclaimed.
// @lib gow2 00372ad8 strcpy
// @lib gow2 00373190 stricmp
void counted_enemies_respawn2(LevelScriptObj* o) {
    if (u32(g_00577e5c) != 0) return;
    g_005752dc = 1u;
    const u32 level = instance_level2(o);
    const s32 links = game_level_links_count2(u32(g_005761f4));
    bool taken = false;
    for (s32 i = 0; i < links; ++i) {
        be<u32> count, kind;
        const char* name = ptr<const char>(game_level_link2(u32(g_005761f4), i, &count, &kind));
        char go[0x20] = {'g', 'o'};
        std::strcpy(go + 2, name);
        if (!taken) {   // the world level the trigger's instance level was made in (+0x88), its header at +4
            const u32 wl = *ptr<be<u32>>(level + 0x88);
            engine::ObjClass* c = engine::obj_class_by_index(u16(*ptr<be<u16>>(wl + 6)));
            c->vt->slot_40(c, ptr<engine::ObjHdr>(wl + 4));
            taken = true;
        }
        engine::instance_cache_prefill_named2(go, s32(u32(count)));
        if (sdk::stricmp(name, "Cerbus00") == 0)
            engine::instance_cache_prefill_named2("goCerpup00", s32(u32(count)));
        else if (sdk::stricmp(name, "Priest10") == 0)
            engine::instance_cache_prefill_named2("goOrders10", s32(u32(count)));
        if (!handler_instance_kept2(o)) continue;
        for (s32 n = s32(u32(count)); n > 0; --n) counted_enemy_respawn2(o, name, s32(u32(kind)));
    }
    if (taken) {
        engine::ObjClass* w = engine::world_class();
        w->vt->slot_44(w);
    }
    if (!handler_instance_kept2(o)) script_group_reclaim2(level);
    g_005752dc = 0u;
}

// @gow2 0002fc58  the game object's (`game`) bit 0 of the flag word for instance `x`'s entity index: index 0 +0x2c0,
// 1 +0x2d0, 2 +0x2e0; any other index 0
u32 game_entity_flag2(u32 game, u32 x) {
    const s32 i = script_entity_index2(x);
    if (u32(i) > 2) return 0;
    static const u32 off[3] = {0x2c0, 0x2d0, 0x2e0};
    return u32(*ptr<be<u32>>(game + off[i])) & 1;
}

// @gow2 0002d0d0  GOW1 trigger_message_counted (new shape): 0 waits for every level (last); 1 (not loading a save)
// with its instance kept fires when +0xb0 holds, else a level record (the save slot's, when its +0xc0 value names
// one, or the instance's level) notes it; loading, unless +0xc0 holds, fn_00026db8; 6 counts (+0xf4) and from an
// entity fires when +0xb8 holds (loading: unless +0xc0 holds, the entity's +0x18 checked against the save);
// 7 keeps its firing time (re-arms, or a count +0xf0); 8 gets it back with its counts (+0xf0, +0xf4)
void trigger_message_counted2(LevelScriptObj* o, void* from, s32 what) {
    auto* e = static_cast<u8*>(from);
    if (what == 0) {
        pending_add2(o, 0x7fffffff);
        return;
    }
    if (what == 1) {
        if (u32(g_00576834) != 0) {
            if (!cond2(o, 0xc0, 3)) counted_enemies_respawn2(o);
            return;
        }
        if (handler_instance_kept2(o)) {
            if (cond2(o, 0xb0, 2)) fire_flagged(o, from, g_005752f8);
            return;
        }
        u8* slot = ptr<u8>(u32(g_00576644));
        if ((u32(*reinterpret_cast<be<u32>*>(slot + 0x1c)) & 4) && u32(*reinterpret_cast<be<u32>*>(slot + 0x14))) {
            const u32 v = cond2(o, 0xc0, 3);
            slot = ptr<u8>(u32(g_00576644));
            const u32 data = (u32(*reinterpret_cast<be<u32>*>(slot + 0x1c)) & 4) ? u32(*reinterpret_cast<be<u32>*>(slot + 0x14)) : 0u;
            if (find_named_or0_2(v, ptr<u8>(data))) {
                slot = ptr<u8>(u32(g_00576644));
                const u32 d = (u32(*reinterpret_cast<be<u32>*>(slot + 0x1c)) & 4) ? u32(*reinterpret_cast<be<u32>*>(slot + 0x14)) : 0u;
                u8* head = ptr<u8>(d + 0x38);
                u32 found = 0;
                for (u32 n = u32(*reinterpret_cast<be<u32>*>(head)); n != addr_of(head); n = u32(*ptr<be<u32>>(n))) {
                    const u32 r = u32(*ptr<be<u32>>(n + 8));
                    if (s16(u16(*ptr<be<u16>>(r + 6))) == 1) {
                        found = r;
                        break;
                    }
                }
                script_group_reclaim2(found);
                return;
            }
        }
        script_group_reclaim2(instance_level2(o));
        return;
    }
    if (what == 6) {
        ow(o, 0xf4) = u32(ow(o, 0xf4)) + 1;
        if (!e) return;
        if (u32(g_00576834) == 0) {
            if (cond2(o, 0xb8, 2)) fire_flagged(o, from, g_005752fc);
            return;
        }
        if (!cond2(o, 0xc0, 3) && game_entity_flag2(u32(g_005761f4), u32(*reinterpret_cast<be<u32>*>(e + 0x18)))) {
            const u32 x = u32(*reinterpret_cast<be<u32>*>(e + 0x18));
            const u32 id = u32(*ptr<be<u32>>(x + 0x1c));
            counted_enemy_respawn2(o, ptr<const char>(id + 10), script_entity_index2(x));
        }
        return;
    }
    if (what == 7) {
        if ((f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) || s32(u32(ow(o, 0xf0))) > 0)
            saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return;
    }
    if (what == 8) {
        o->fired_at = *reinterpret_cast<const be<f32>*>(e + 0xc);
        ow(o, 0xf0) = u32(*reinterpret_cast<const be<u16>*>(e + 0x12));
        ow(o, 0xf4) = u32(*reinterpret_cast<const be<u16>*>(e + 0x14));
    }
}

// @gow2 00024a30  GOW1 trigger_message_on1 0x238a8: polled (list +0x30) unless its mode (+0x4c) is 1 or 5, waits for its
// level (priority 10000); 7 keeps its last firing time (when it re-arms), 8 gets it back; 6 from no one: out of the
// list; on event 1 it fires by mode: 1 its instance kept, 2 the entity came from its instance, 3 any entity, 4 an
// entity naming it, 5 always
void trigger_message_on1_2(LevelScriptObj* o, void* from, s32 what) {
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x30);
    if (what == 0) {
        if (u16(o->rec_4c) != 1 && u16(o->rec_4c) != 5) poll_add2(list, o, what);
        pending_add2(o, 10000);
        return;
    }
    if (static const char* kl = std::getenv("GOWC_KEEPLOG"); kl && (what == 7 || what == 8) && std::strstr(o->name.get(), kl))
        std::fprintf(stderr, "[keep] on1 %s msg %d fired %.2f rearm %.2f saved %.2f\n", o->name.get(), what, f32(o->fired_at),
                     trigger_rearm2(o), from ? f32(*reinterpret_cast<const be<f32>*>(static_cast<const u8*>(from) + 0xc)) : -1.0f);   // (PC test aid, b185)
    if (what == 7) {
        if (f32(o->fired_at) > 0.0f && trigger_rearm2(o) > 0.0f) saved_delay_keep2(f32(o->fired_at), o, 0, 0);
        return;
    }
    if (what == 8) {
        o->fired_at = *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(from) + 0xc);
        return;
    }
    if (what == 6 && !from) {
        poll_remove2(list, o);
        return;
    }
    auto* e = static_cast<u8*>(from);
    switch (u16(o->rec_4c)) {
    case 1:
        if (what == 1 && handler_instance_kept2(o)) trigger_fire2(o, e);
        return;
    case 2:
        if (what != 1 || !e) return;
        if (const u32 lvl = *reinterpret_cast<const be<u32>*>(e + 0x24)) {
            if (*ptr<be<u32>>(lvl + 0x5c) == addr_of(o->instance.get())) trigger_fire2(o, e);
        }
        return;
    case 3:
        if (what == 1 && e) trigger_fire2(o, e);
        return;
    case 4:
        if (what == 1 && e && entity_names_handler2(e, o)) trigger_fire2(o, e);
        return;
    case 5:
        if (what == 1) trigger_fire2(o, e);
        return;
    default:
        return;
    }
}

namespace {

// @gow2 00015e54  GOW1 init_d10d8 0x169e8 (near): two strings, then floats 1.0 / 0 / 1.0 (GOW1: 1.0 and three ints
// -1), a string, two ints and two bools; the base; a bool; the count (+0xf8) cleared
void init_511100(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params_read(o, 0, 2, 0, kScriptString, w, n);
    params(o)[2] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // 1.0 (lis r5, 0x3f80)
    params(o)[3] = param_read(o, 0, w, n, kScriptFloat);
    params(o)[4] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // 1.0
    params(o)[5] = param_read(o, 0, w, n, kScriptString);
    params_read(o, 6, 2, 0, kScriptInt, w, n);
    params_read(o, 8, 2, 0, kScriptBool, w, n);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
    params(o)[10] = param_read(o, 0, w, n, kScriptBool);
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xf8) = 0;
}

// @gow2 000161cc  GOW1 init_d1100 0x16d6c (near): int 0, int -1, two bools, a string, two ints, a string, an int, a
// string (GOW1: three ints, int -1, int, string); the base; both counters (+0xf0 let through, +0xf4) cleared
void init_511128(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 0, w, n, kScriptInt);
    params(o)[1] = param_read(o, 0xffffffff, w, n, kScriptInt);
    params_read(o, 2, 2, 0, kScriptBool, w, n);
    params(o)[4] = param_read(o, 0, w, n, kScriptString);
    params_read(o, 5, 2, 0, kScriptInt, w, n);
    params(o)[7] = param_read(o, 0, w, n, kScriptString);
    params(o)[8] = param_read(o, 0, w, n, kScriptInt);
    params(o)[9] = param_read(o, 0, w, n, kScriptString);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
    auto* c = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xf0);
    c[1] = 0;
    c[0] = 0;
}

// @gow2 00016814  GOW1 init_d1178 0x173b8 (near): eight ints, a float 1.0; the base; then ints, a float 0 and an int
// (GOW1: two ints)
void init_5111a0(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params_read(o, 0, 8, 0, kScriptInt, w, n);
    params(o)[8] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // 1.0
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
    params_read(o, 9, 2, 0, kScriptInt, w, n);
    params(o)[11] = param_read(o, 0, w, n, kScriptFloat);
    params(o)[12] = param_read(o, 0, w, n, kScriptInt);
}

// the base's init is the pure virtual call (0x390828, sdk::pure_virtual_called)
void init_pure(LevelScriptObj*, const be<u16>*, u32) { sdk::pure_virtual_called(); }

template <class T>
T pick(void (*f)()) { return reinterpret_cast<T>(f); }

#define LSO_VT2(init, msg, run, act) \
    {level_script_obj_enabled, level_script_obj_destruct, level_script_obj_destroy, init, msg, run, act, nullptr, nullptr, nullptr}

}  // namespace

namespace {
u32 dword(const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); }

// the eval flags a play mode asks for: 4 (mode bit 4), 1 (bit 2), else 2
u32 anim_mode_eval_flags2(u32 mode) { return (mode & 4) ? 4u : (mode & 2) ? 1u : 2u; }
}  // namespace

// @gow2 000183bc  (GOW1 anim_player_clip 0x18d6c; GOW2 has 17 layers, a bank's clip offsets at +0x34) the index (in
// the player's definition) of the clip its first busy channel runs (-1: none)
s32 anim_player_clip2(engine::Obj* anim) {
    for (u32 layer = 0; layer != 0x11; ++layer) {
        u8* ch = engine::anim_player_channel(anim, layer);
        if (!ch) continue;
        u8* busy = engine::anim_first_busy(ch);
        if (!busy) continue;
        const u8* def = reinterpret_cast<const u8*>(anim->def.get());
        const u32 target = dword(busy, 0x3c);
        const s32 count = s32(dword(def, 0x14));
        const u32 banks = *reinterpret_cast<const be<u16>*>(def + 0x12);
        for (s32 i = 0; i < count; ++i) {
            u32 clip = 0;
            u32 k = u32(i);
            for (u32 b = 0; b < banks; ++b) {
                const u8* bank = def + dword(def, 0x18 + 4 * b);
                const u32 n = dword(bank, 0xc);
                if (k < n) {
                    if (!(dword(bank, 8) & 0x20000)) clip = addr_of(bank) + dword(bank, 0x34 + 4 * k);
                    break;
                }
                k -= n;
            }
            if (clip == target) return i;
        }
    }
    return -1;
}

namespace {
// "$name" (GOW1 material_anim_player 0x25adc's inline part): the anim player (+0x4c; GOW1 +0x44) of the material
// "MAT_<name>" (found with the instance's level current) on the instance's model (class 15); null when none
engine::Obj* material_anim_player2(engine::Instance* in, const char* name) {
    char buf[0x20];
    std::memset(buf, 0, sizeof buf);
    std::memcpy(buf, "MAT_", 4);   // (the PS3 copies "MAT_" and the string's terminating byte)
    for (const char* p = name; *p; ++p) {
        if (*p != ' ' && *p != '\t') {
            std::strncpy(buf + 4, p, 0x1c);
            buf[0x1f] = 0;
            break;
        }
    }
    engine::ObjClass* ic = engine::obj_class_by_index(1);
    u8* level = static_cast<u8*>(ic->vt->slot_50(ic, reinterpret_cast<engine::ObjHdr*>(in)));
    u8* owner = ptr<u8>(dword(level, 0x88));   // a C++ object, ObjHdr at +4
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(owner + 4);
    engine::ObjClass* oc = engine::obj_class_by_index(*reinterpret_cast<be<u16>*>(owner + 6));
    oc->vt->slot_40(oc, hdr);
    void* mat = engine::find_named(buf);
    engine::ObjClass* world = engine::obj_class_by_index(0x16);
    world->vt->slot_44(world);
    if (!mat) return nullptr;
    const u32 link = *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[15]) * 4);
    const u32 model = link ? link - 0x14 : 0;
    const u8* list = ptr<u8>(dword(ptr<u8>(model), 0xd0));   // (the PS3 reads through a null model as well)
    const s32 count = s32(dword(list, 4));
    if (count <= 0) return nullptr;
    const u8* items = ptr<u8>(dword(list, 8));
    for (s32 i = 0; i < count; ++i) {
        u8* item = ptr<u8>(dword(items, 4 * u32(i)));
        if (item == mat) return ptr<engine::Obj>(dword(item, 0x4c));
    }
    return nullptr;
}
}  // namespace

// @gow2 000255fc  (GOW1 act_anim_clip 0x25adc) type 0x5111c8's act: an animation clip played on the instance's anim
// player (class 3; its +0x28 flag 2 cleared): the clip parameter (+0xa0, a string) is "!<index>", "$<material>"
// (the material's own player, clip 0) or a clip name (its hash against each clip's +0x20); empty: the player
// rewound and stopped. The mode (+0xa8): 0x10 deactivates the player, 0x11 only activates it, 0x12 seeks to the
// time (+0xb8) and stops; otherwise the clip is started with a -1 blend (kept when it runs already in the same
// eval mode and mode bit 8 is set) at the speed (+0xb0; bit 1 backwards, from the end when the time is 0 or less),
// bit 8 keeping the position, bits 2 / 4 the eval flags 1 / 4 (else 2), with GOW2's 0x08000000
void act_anim_clip2(LevelScriptObj* o, engine::Instance* in, ScriptEntity* e) {
    if (!in) return;
    handler_instance_keep2(o, in);
    (void)e;
    engine::Obj* anim = nullptr;
    auto clear_2 = [](engine::Obj* a) {
        auto& fl = *reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(a) + 0x28);
        fl = u16(u16(fl) & ~2u);
    };
    if (const u32 link = *ptr<be<u32>>(addr_of(in) + 0xb8 + u32(g_007eec74[3]) * 4)) {
        anim = ptr<engine::Obj>(link - 0x14);
        if (anim) clear_2(anim);
    }
    const char* name = ptr<const char>(param_value2(o, 0, kScriptString));   // 0xa0
    auto speed_of = [](engine::Obj* a) -> be<f32>& {
        return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(a) + 0x2c);
    };
    if (!name || name[0] == 0) {
        if (anim) {
            engine::anim_player_seek2(anim, 0.0f);
            speed_of(anim) = 0.0f;
        }
        return;
    }
    s32 target = -1;   // the clip by index
    if (name[0] == '!') {
        target = s32(std::strtol(name + 1, nullptr, 10));
    } else if (name[0] == '$') {
        anim = material_anim_player2(in, name + 1);
        if (!anim) return;
        clear_2(anim);
        target = 0;
    }
    if (!anim) return;
    const u8* def = reinterpret_cast<const u8*>(anim->def.get());
    const u32 hash = engine::name_hash(name, 0);
    const u32 banks = *reinterpret_cast<const be<u16>*>(def + 0x12);
    const s32 want = s16(u16(u32(target)));
    s32 clip = -1;
    s32 index = 0;   // the clips counted over the banks
    for (u32 b = 0; b < banks && clip < 0; ++b) {
        const u8* bank = def + dword(def, 0x18 + 4 * b);
        const u32 n = dword(bank, 0xc);
        for (u32 k = 0; k < n; ++k, ++index) {
            if (want == index) {
                clip = index;
                break;
            }
            const u8* c = bank + dword(bank, 0x34 + 4 * k);
            if (dword(c, 0x20) == hash) {
                clip = index;
                break;
            }
        }
    }
    if (clip < 0) return;

    const u32 mode = param_value2(o, 1, kScriptInt);   // 0xa8
    engine::ObjClass* ac = engine::obj_class_of(anim);
    if (mode == 0x10) {
        if (u16(anim->state) & 4) ac->vt->deactivate(ac, anim);
        return;
    }
    if (!(u16(anim->state) & 4)) ac->vt->activate(ac, anim);
    if (mode == 0x11) return;
    const bool running = anim_player_clip2(anim) == clip &&
                         (engine::anim_player_flags(anim) & 7) == anim_mode_eval_flags2(mode) && (mode & 8);
    if (!running) {
        if (engine::anim_player_flags(anim) & 0x108) engine::anim_play_clip2(-1.0f, anim, u32(clip), nullptr, 0, 1, 0);
        be<u32> started[0x80];
        const u32 n = engine::anim_play_clip2(-1.0f, anim, u32(clip), started, 0x80, 1, 0);
        for (u32 i = 0; i < n; ++i) {
            if (auto* s = ptr<engine::Obj>(u32(started[i]))) engine::vcall<void>(s, 7);
        }
    }
    const u32 tw = param_value2(o, 3, kScriptFloat);   // 0xb8
    f32 time = std::bit_cast<f32>(tw);
    if (mode == 0x12) {
        engine::anim_player_seek2(anim, time);
        speed_of(anim) = 0.0f;
        return;
    }
    const f32 speed = std::bit_cast<f32>(param_value2(o, 2, kScriptFloat));   // 0xb0
    speed_of(anim) = (mode & 1) ? -speed : speed;
    if (!(mode & 8)) {
        if ((mode & 1) && time <= 0.0f) time = engine::anim_player_length2(anim);
        engine::anim_player_seek2(anim, time);
    }
    engine::anim_player_clear_eval_flags(anim, 7);
    engine::anim_player_set_eval_flags(anim, 0x08000000u | anim_mode_eval_flags2(mode));
    // (PC test aid, b190: GOWC_FIRELOG names the clip act; its clip, mode, speed, start time and length)
    if (static const char* fl = std::getenv("GOWC_FIRELOG"); fl && std::strstr(o->name.get(), fl))
        std::fprintf(stderr, "[clip] %s clip %d mode %x speed %.3f time %.3f len %.3f\n", o->name.get(), clip, mode, speed, time,
                     engine::anim_player_length2(anim));
    if (static const char* fl = std::getenv("GOWC_FIRELOG"); fl && std::strstr(o->name.get(), fl)) {   // (b192: its evaluators' rate, clip start
        u8* a = reinterpret_cast<u8*>(anim);                                                         //  / length and the time rate)
        const u32 head = addr_of(a + 0x20);
        std::fprintf(stderr, "[clip]   group %d inst scale %.3f time rate %.5f:", s32(s16(u16(*reinterpret_cast<be<u16>*>(a + 0x2a)))),
                     f32(*reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(in) + 0x108)), f32(engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(a), 0)));
        u32 shown = 0;
        for (u32 n = u32(*ptr<be<u32>>(head)); n != head && shown < 6; n = u32(*ptr<be<u32>>(n))) {
            u8* ch = ptr<u8>(n - 4);
            const u32 th = addr_of(ch + 0x18);
            for (u32 tn = u32(*ptr<be<u32>>(th)); tn != th && shown < 6; tn = u32(*ptr<be<u32>>(tn))) {
                const u32 eh = tn - 4 + 0xc;
                for (u32 en = u32(*ptr<be<u32>>(eh)); en != eh && shown < 6; en = u32(*ptr<be<u32>>(en)), ++shown) {
                    u8* e = ptr<u8>(en - 4);
                    const u32 d = u32(*reinterpret_cast<be<u32>*>(e + 0x3c));
                    std::fprintf(stderr, " [rate %.3f t %.3f e14 %.3f d0c %.3f d14 %.3f d6c %.3f]", f32(*reinterpret_cast<be<f32>*>(e + 0x10)),
                                 f32(*reinterpret_cast<be<f32>*>(e + 0xc)), f32(*reinterpret_cast<be<f32>*>(e + 0x14)),
                                 d ? f32(*ptr<be<f32>>(d + 0xc)) : 0.0f, d ? f32(*ptr<be<f32>>(d + 0x14)) : 0.0f, d ? f32(*ptr<be<f32>>(d + 0x6c)) : 0.0f);
                }
            }
        }
        std::fprintf(stderr, "\n");
    }
}

// the base (GOW2 0x511038; GOW1 g_level_script_obj_vt 0x4d1010). Its message / run / act are the shared empty
// function 0x39b56c..0x39b574 (script_entity_shared.cpp).
const LevelScriptObjVt g_level_script_obj_vt = LSO_VT2(init_pure, message_none, run_none, act_none);

namespace {
const LevelScriptObjVt k_vt_511060 = LSO_VT2(init_d1038, trigger_keep_message2, run_by_target2,   // GOW1 0x4d1038
                                             act_sound_mode2);
const LevelScriptObjVt k_vt_511088 = LSO_VT2(init_d1060, message_none, run_none, act_none);   // GOW1 0x4d1060
const LevelScriptObjVt k_vt_5110b0 = LSO_VT2(init_d1088, level_data_message2, run_none, act_none);   // 0x4d1088
const LevelScriptObjVt k_vt_5110d8 = LSO_VT2(init_d1088, global_data_message2, run_none, act_none);   // 0x4d10b0
const LevelScriptObjVt k_vt_511100 = LSO_VT2(init_511100, trigger_message_counted11_2, run_act, act_level_obj2);
const LevelScriptObjVt k_vt_511128 = {   // GOW1 0x4d1100
    enabled_counted, level_script_obj_destruct, level_script_obj_destroy, init_511128, trigger_message_counted2,
    run_act, act_spawn_enemy2, nullptr, nullptr, nullptr,
};
const LevelScriptObjVt k_vt_511150 = LSO_VT2(init_d1128, polled_message2, run_none, act_none);   // 0x4d1128
const LevelScriptObjVt k_vt_511178 = LSO_VT2(init_d1150, trigger_keep_message2, run_event2,
                                             act_message2);   // GOW1 0x4d1150
const LevelScriptObjVt k_vt_5111a0 = LSO_VT2(init_5111a0, trigger_keep_message2, run_by_target2,
                                             act_parts2);   // GOW1 0x4d1178
const LevelScriptObjVt k_vt_5111c8 = LSO_VT2(init_d11c8, trigger_message_e7c2, run_by_target2,
                                             act_anim_clip2);   // GOW1 0x4d11c8
const LevelScriptObjVt k_vt_5111f0 = LSO_VT2(init_d1150, trigger_message_flow2, handler_links_fire2, act_none);
const LevelScriptObjVt k_vt_511218 = LSO_VT2(init_base, trigger_message_on6_2, handler_links_fire2, act_none);
const LevelScriptObjVt k_vt_511240 = LSO_VT2(init_base, trigger_message_on1_2, handler_links_fire2, act_none);
const LevelScriptObjVt k_vt_511268 = LSO_VT2(init_base, trigger_message_on4_2, handler_links_fire2, act_none);
const LevelScriptObjVt k_vt_511290 = LSO_VT2(init_base, trigger_message_on2_2, handler_links_fire2, act_none);

// one of a type: `size` bytes from the current heap, the base made, `extra` parameters cleared
LevelScriptObj* make(u32 size, const LevelScriptObjVt* vt, u32 extra) {
    auto* o = static_cast<LevelScriptObj*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    level_script_obj_construct(o);
    for (u32 i = 0; i < extra; ++i) params(o)[i].code = -1;
    o->vt = vt;
    for (u32 i = 0; i < extra; ++i) params(o)[i].value = 0;
    return o;
}

}  // namespace

// the factories (script_vars.cpp's handler table)
// @gow2 0039be04
LevelScriptObj* level_script_make_511060() { return make(0xd0, &k_vt_511060, 6); }
// @gow2 0039beb8  the default type (its records are entities)
LevelScriptObj* level_script_make_511088() { return make(0xa0, &k_vt_511088, 0); }
// @gow2 0039bf1c
LevelScriptObj* level_script_make_5110b0() { return make(0x128, &k_vt_5110b0, 17); }
// @gow2 0039bfbc
LevelScriptObj* level_script_make_5110d8() { return make(0x128, &k_vt_5110d8, 17); }
// @gow2 0039c05c  (its count at +0xf8 is left as the heap gives it; the init clears it)
LevelScriptObj* level_script_make_511100() { return make(0xfc, &k_vt_511100, 11); }
// @gow2 0039c16c  (its counters at +0xf0 are left; the init clears them)
LevelScriptObj* level_script_make_511128() { return make(0xf8, &k_vt_511128, 10); }
// @gow2 0039c268
LevelScriptObj* level_script_make_511150() { return make(0xb0, &k_vt_511150, 2); }
// @gow2 0039c2ec
LevelScriptObj* level_script_make_511178() { return make(0xb8, &k_vt_511178, 3); }
// @gow2 0039c37c
LevelScriptObj* level_script_make_5111a0() { return make(0x108, &k_vt_5111a0, 13); }
// @gow2 0039c4b4
LevelScriptObj* level_script_make_5111c8() { return make(0xc0, &k_vt_5111c8, 4); }
// @gow2 0039bbd4
LevelScriptObj* level_script_make_5111f0() { return make(0xb8, &k_vt_5111f0, 3); }
// @gow2 0039bc74
LevelScriptObj* level_script_make_511218() { return make(0xa0, &k_vt_511218, 0); }
// @gow2 0039bcd8
LevelScriptObj* level_script_make_511240() { return make(0xa0, &k_vt_511240, 0); }
// @gow2 0039bd3c
LevelScriptObj* level_script_make_511268() { return make(0xa0, &k_vt_511268, 0); }
// @gow2 0039bda0
LevelScriptObj* level_script_make_511290() { return make(0xa0, &k_vt_511290, 0); }

}  // namespace gowc::game

#include "gow2/engine/coll2.h"
#include "gow1/engine/sphere_table.h"
#include <cmath>
extern "C" { extern gowc::be<gowc::u32> g_006b9ce8; extern gowc::be<gowc::u32> g_0057683c; extern gowc::be<gowc::u32> g_00576838; }   // the default collision level
namespace gowc::game { u32 trigger_listeners2(u32 key, s32 sub, s32 first); }   // 0x1fdd4 (script_frame2.cpp)

// (PC test aid, not PS3 code; GOWC_WARP's "scripts" / "fire" commands, player2.cpp)
// "scripts <part|->": every script object of the two visited records whose name holds part (case-insensitive): its
// type (vtable), whether it is enabled, its place and the names it fires (links). "fire <name>": that object's run
// queued now (as trigger_fire2 after its delay, but also when it is disabled).
namespace gowc::game {
namespace {
const char* lso_type_name(const LevelScriptObj* o) {
    const LevelScriptObjVt* v = o->vt.get();
    static const std::pair<const LevelScriptObjVt*, const char*> kTypes[] = {
        {&g_level_script_obj_vt, "base"}, {&k_vt_511060, "sound"}, {&k_vt_511088, "entity"},
        {&k_vt_5110b0, "leveldata"}, {&k_vt_5110d8, "globaldata"}, {&k_vt_511100, "levelobj"},
        {&k_vt_511128, "spawn"}, {&k_vt_511150, "polled"}, {&k_vt_511178, "message"}, {&k_vt_5111a0, "parts"},
        {&k_vt_5111c8, "animclip"}, {&k_vt_5111f0, "flow"}, {&k_vt_511218, "on6"}, {&k_vt_511240, "on1"},
        {&k_vt_511268, "on4"}, {&k_vt_511290, "on2"},
    };
    for (const auto& [t, n] : kTypes)
        if (t == v) return n;
    return "other";
}
bool name_has(const char* n, const char* part) {
    if (!n) return false;
    if (part[0] == '-' && part[1] == 0) return true;
    for (const char* s = n; *s; ++s) {
        u32 i = 0;
        while (part[i] && s[i] && std::tolower(u8(s[i])) == std::tolower(u8(part[i]))) ++i;
        if (!part[i]) return true;
    }
    return false;
}
template <class F> void each_script_obj(F f) {
    for (u32 k = 0; k < 2; ++k) {
        u8* r = g_0058cabc + 0x7c * k;
        const u32 n = u16(*reinterpret_cast<be<u16>*>(r + 0x72));
        const u32 list = u32(*reinterpret_cast<be<u32>*>(r + 0x74));
        if (!list) continue;
        for (u32 i = 0; i < n; ++i)
            if (const u32 h = u32(ptr<be<u32>>(list)[i])) f(k, ptr<LevelScriptObj>(h));
    }
}
}  // namespace

// PC harness (no PS3 counterpart): exposes lso_type_name for the "scripts" command
const char* level_script_type_name2(const LevelScriptObj* o) { return lso_type_name(o); }

void script_entities_dump2(s32 id);   // (PC test aid, script_spawn2.cpp)
engine::Mat4* grapple_point_matrix2(engine::Mat4* out, u32 pt);   // 0x10f45c (game_systems2.cpp; n1 "grapples")
u32 grapple_point_active2(u32 pt);                                 // 0x10f5c0 (game_systems2.cpp)
void script_test_command2(const char* cmd) {
    char buf[256] = {};
    std::strncpy(buf, cmd, sizeof buf - 1);
    for (char* c = buf; *c; ++c)
        if (*c == '\r' || *c == '\n') *c = 0;
    for (size_t l = std::strlen(buf); l && buf[l - 1] == ' '; --l) buf[l - 1] = 0;   // (the driver pads with spaces)
    if (std::strncmp(buf, "scripts ", 8) == 0) {
        for (u32 i = 0; i < 16; ++i)   // (n1: the variable tables' slots, to name a code's table numbers)
            if (const u32 tb = addr_of(engine::g_script_tables.tables[i].get())) std::fprintf(stderr, "script table %u: %08x\n", i, tb);
        each_script_obj([&](u32 k, LevelScriptObj* o) {
            if (!name_has(o->name.get(), buf + 8)) return;
            // (the enabled parameter's last value, not evaluated: "*" when it is code; evaluating it here faulted
            // on some objects)
            std::fprintf(stderr, "script: r%u %s type %s on %u%s pick %u at %.0f %.0f %.0f ->", k, o->name.get(),
                         lso_type_name(o), u32(o->enabled.value), s32(o->enabled.code) != -1 ? "*" : "",
                         u32(u16(o->rec_4c)), f32(o->xform[12]), f32(o->xform[13]), f32(o->xform[14]));   // (b182: + the picking mode)
            // (b191: the id parameter +0x98: an event-6 listener's entity id, a spawn's entity id; its last value, "*" when code)
            std::fprintf(stderr, " id %d%s fired_at %.2f", s32(u32(o->base[5].value)), s32(o->base[5].code) != -1 ? "*" : "",
                         f32(o->fired_at));   // (b192: the last fire's script time, 0 never)
            if (!std::strcmp(lso_type_name(o), "spawn")) {   // (b191: a spawn act's count, handler count, the two flags, +0xf0 / +0xf4)
                const ScriptParam* sp = params(o);
                std::fprintf(stderr, " count %d%s hcount %d%s b0 %d%s respawn %d%s fired %u ended %u", s32(u32(sp[0].value)), s32(sp[0].code) != -1 ? "*" : "",
                             s32(u32(sp[1].value)), s32(sp[1].code) != -1 ? "*" : "", s32(u32(sp[2].value)), s32(sp[2].code) != -1 ? "*" : "",
                             s32(u32(sp[3].value)), s32(sp[3].code) != -1 ? "*" : "",
                             u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0xf0)),
                             u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0xf4)));
            }
            if (const u32 in = addr_of(o->instance.get()))   // its instance's definition name (+0x1c -> +8)
                if (const u32 d = u32(*ptr<be<u32>>(in + 0x1c))) std::fprintf(stderr, " [%s]", ptr<const char>(d + 8));
            u8* rec = g_0058cabc + 0x7c * s32(s16(o->record));
            const be<u32>* hs = ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(rec + 0x74)));
            const u32 cnt = u16(*reinterpret_cast<be<u16>*>(rec + 0x72));
            for (s32 i = 0; i < s32(u16(o->link_count)); ++i) {
                const u32 id = u16(o->links.get()[i]);
                const u32 h = id < cnt ? u32(hs[id]) : 0u;
                std::fprintf(stderr, " %s", h ? ptr<LevelScriptObj>(h)->name.get() : "?");
            }
            if (s32(o->enabled.code) != -1) {   // (n1: the enabled code's first 40 bytes)
                const u8* b = ptr<const u8>(u32(o->code) + u32(s32(o->enabled.code)));
                std::fprintf(stderr, " | on-code");
                for (u32 i = 0; i < 40; ++i) std::fprintf(stderr, " %02x", b[i]);
                for (u32 i = 0; i + 2 < 24; ++i)   // (its pushed strings, opcode 14: the code base + s16)
                    if (b[i] == 0x0e) {
                        const s16 off = s16(u16(b[i + 1] | (b[i + 2] << 8)));
                        std::fprintf(stderr, " str+%x \"%.40s\"", u32(u16(off)), ptr<const char>(u32(o->code) + u32(s32(off))));
                    }
            }
            if (std::getenv("GOWC_SCRIPTCODE")) {   // (n1: the whole code block, up to its name in the record)
                const u32 c0 = u32(o->code), c1 = addr_of(o->name.get());
                if (c0 && c1 > c0 && c1 - c0 < 0x4000) {
                    std::fprintf(stderr, " | code");
                    for (u32 i = c0; i < c1; ++i) std::fprintf(stderr, " %02x", *ptr<const u8>(i));
                }
            }
            std::fprintf(stderr, "\n");
        });
    } else if (std::strncmp(buf, "var ", 4) == 0 || std::strncmp(buf, "varr ", 5) == 0) {
        // (b184 test aid) "var t i [v]": script variable i (hex) of table t (0..7); with v, written first. The
        // level data table (3) is the running object's record's: the first object of record 1 runs meanwhile.
        // (b185) "varr r t i [v]": the same with the first object of record r
        const bool by_rec = buf[3] == 'r';
        unsigned rec = 1, t = 0, i = 0;
        int v = 0;
        const int got = by_rec ? std::sscanf(buf + 5, "%u %u %x %d", &rec, &t, &i, &v) - 1
                               : std::sscanf(buf + 4, "%u %x %d", &t, &i, &v);
        LevelScriptObj* run = nullptr;
        each_script_obj([&](u32 k, LevelScriptObj* o) { if (k == rec && !run) run = o; });
        if (got >= 2 && t < 8 && run) {
            const bep<ScriptObj> was = script_eval_obj();
            script_eval_obj() = reinterpret_cast<ScriptObj*>(run);
            if (engine::ScriptVarTable* tb = engine::g_script_tables.tables[t].get()) {
                if (got == 3) tb->vt->write(tb, u16(i), u32(v));
                be<u32> out = 0u;
                tb->vt->read(tb, u16(i), &out);
                std::fprintf(stderr, "var t%u[%x] = %d\n", t, i, s32(u32(out)));
            }
            script_eval_obj() = was;
        }
    } else if (std::strncmp(buf, "trigat ", 7) == 0) {
        // "trigat x y z": the trigger query entity_frame2 makes at a point (table 3, its category), each
        // hit's owner instance (definition name), material id and the listeners of that (owner, low half of the id)
        float x = 0, y = 0, z = 0;
        std::sscanf(buf + 7, "%f %f %f", &x, &y, &z);
        CollHitList2 hits;
        ::g_ptdbg2 = std::strstr(buf, " v") ? 1 : 0;   // (b192: "trigat x y z v" also prints each candidate's shape test)
        const s32 n = coll_level_point_query2(3, 0xff9ce00fu, engine::Vec4{x, y, z, 1.0f}, 0, &hits);
        ::g_ptdbg2 = 0;
        std::fprintf(stderr, "trigat %.0f %.0f %.0f: %d hits\n", x, y, z, n);
        for (s32 i = 0; i < n; ++i) {
            const u32 in = hits.e[i].owner;
            const u32 d = in ? u32(*ptr<be<u32>>(in + 0x1c)) : 0u;
            const s32 sub = s32(s16(u16(u32(hits.e[i].mat_id))));
            std::fprintf(stderr, "trigat  owner %08x [%s] mat %08x:", in, d ? ptr<const char>(d + 8) : "?",
                         u32(hits.e[i].mat_id));
            for (u32 o = trigger_listeners2(in, sub, 1); o; o = trigger_listeners2(in, sub, 0))
                std::fprintf(stderr, " %s", ptr<LevelScriptObj>(o)->name.get());
            std::fprintf(stderr, "\n");
        }
    } else if (std::strncmp(buf, "trigall ", 8) == 0) {
        // "trigall <part|->": every entry of the default level's trigger sphere table (3) whose
        // collision object's owner instance has a definition name holding part: its sphere and category masks
        auto* l = ptr<u8>(u32(g_006b9ce8));
        auto* t = ptr<engine::SphereTable>(u32(*reinterpret_cast<be<u32>*>(l + 0x103c + 4 * 3)));
        std::fprintf(stderr, "trigall: table 3 used %d of %u\n", t ? s32(t->used) : -1, t ? u32(t->capacity) : 0u);
        for (s32 i = 0; t && i < s32(t->used); ++i) {
            const engine::SphereEntry& e = t->entries.get()[i];
            const u32 co = e.owner;
            const u32 in = co ? u32(*ptr<be<u32>>(co + 0x18)) : 0u;   // (the collision object's owner instance, +0x18)
            const u32 d = in ? u32(*ptr<be<u32>>(in + 0x1c)) : 0u;
            const char* nm = d ? ptr<const char>(d + 8) : "?";
            if (!name_has(nm, buf + 8)) continue;
            std::fprintf(stderr, "trigall %d [%s] obj %08x at %.0f %.0f %.0f r %.0f mask %08x cat %08x\n", i, nm, co,
                         f32(e.sphere.x), f32(e.sphere.y), f32(e.sphere.z), f32(e.sphere.w), u32(e.collides_with),
                         u32(e.category));
        }
    } else if (std::strncmp(buf, "trigrid ", 8) == 0) {
        // "trigrid x0 x1 z0 z1 y step": the trigat query on an xz grid at height y; one line per point
        // that hits, with each hit's owner definition name and the low half of its id
        float x0 = 0, x1 = 0, z0 = 0, z1 = 0, y = 0, st = 100;
        std::sscanf(buf + 8, "%f %f %f %f %f %f", &x0, &x1, &z0, &z1, &y, &st);
        if (st < 10) st = 10;
        for (float z = z0; z <= z1; z += st)
            for (float x = x0; x <= x1; x += st) {
                CollHitList2 hits;
                const s32 n = coll_level_point_query2(3, 0xff9ce00fu, engine::Vec4{x, y, z, 1.0f}, 0, &hits);
                if (n <= 0) continue;
                std::fprintf(stderr, "trigrid %.0f %.0f %.0f:", x, y, z);
                for (s32 i = 0; i < n; ++i) {
                    const u32 in = hits.e[i].owner;
                    const u32 d = in ? u32(*ptr<be<u32>>(in + 0x1c)) : 0u;
                    std::fprintf(stderr, " %s/%x", d ? ptr<const char>(d + 8) : "?", u32(hits.e[i].mat_id) & 0xffffu);
                }
                std::fprintf(stderr, "\n");
            }
    } else if (std::strncmp(buf, "climbscan ", 10) == 0) {
        // "climbscan cx cz y0 y1 dy r": horizontal segments out from (cx, y, cz) every 15 degrees, length
        // r, at heights y0..y1; prints each hit with its surface flags (+0x258 table, 0x18 = climb) and ground
        // flags (+0x254). "climbscan ... 0" (r 0): the floor under each grid point instead (a segment 3000 down).
        float cx = 0, cz = 0, y0 = 0, y1 = 0, dy = 20, r = 300;
        unsigned qmask = 0x49030042u;   // (b193) a 7th number (hex): the query's skip mask (a push box: c030042)
        std::sscanf(buf + 10, "%f %f %f %f %f %f %x", &cx, &cz, &y0, &y1, &dy, &r, &qmask);
        if (dy < 4) dy = 4;
        const CollQuery2 sq = coll_query2();
        const CollHit2 sh = coll_hit2();
        auto query = [qmask] {
            CollQuery2& q = coll_query2();
            q._20 = 0u;
            q._00 = 0xfe14e008u;
            q.mask = qmask;
            q.flags = 2u;
            q._10[0] = 0u;
            q._10[1] = 0u;
            q._10[2] = 0u;
            q.report = nullptr;
            q.data = 0u;
        };
        for (float y = y0; y <= y1; y += dy)
            for (int a = 0; a < 24; ++a) {
                const float an = float(a) * 0.2617994f;
                query();
                const u32 hit = level_hit_segment2(u32(g_006b9ce8), engine::Vec4{cx, y, cz, 1.0f},
                                                   engine::Vec4{cx + std::cos(an) * r, y, cz + std::sin(an) * r, 1.0f});
                if (!hit) continue;
                const CollHit2& h = coll_hit2();
                const u32 mat = h.material;
                const u32 sf = mat ? u32(*ptr<be<u32>>(mat + u32(g_00576838))) : 0u;
                const u32 gf = mat ? u32(*ptr<be<u32>>(mat + u32(g_0057683c))) : 0u;
                // (b189) the collision object's owner instance (+0x18) and its definition's name
                const u32 own = u32(h.shape) ? u32(*ptr<be<u32>>(u32(h.shape) + 0x18)) : 0u;
                const u32 odef = own ? u32(*ptr<be<u32>>(own + 0x1c)) : 0u;
                std::fprintf(stderr, "climbscan y %.0f a %d at %.0f %.0f %.0f n %.2f %.2f %.2f sf %08x gf %08x own %08x %s%s\n", y,
                             a * 15, f32(h.point.x), f32(h.point.y), f32(h.point.z), f32(h.normal.x),
                             f32(h.normal.y), f32(h.normal.z), sf, gf, own, odef ? ptr<const char>(odef + 8) : "-",
                             (sf & 0x18) ? " CLIMB" : "");
            }
        coll_query2() = sq;
        coll_hit2() = sh;
    } else if (std::strncmp(buf, "entities ", 9) == 0) {   // (b191) the script entities, all or one id (script_spawn2.cpp)
        script_entities_dump2(buf[9] == '-' ? -1 : std::atoi(buf + 9));
    } else if (std::strncmp(buf, "collobjs ", 9) == 0) {   // (b190) the collision objects near x z (coll_level.cpp)
        float x = 0, z = 0, r = 100;
        std::sscanf(buf + 9, "%f %f %f", &x, &z, &r);
        engine::coll_dump_near2(x, z, r);
    } else if (std::strncmp(buf, "floorgrid ", 10) == 0) {
        // "floorgrid x0 x1 z0 z1 ytop step": the first surface under each grid point (3000 down from ytop)
        float x0 = 0, x1 = 0, z0 = 0, z1 = 0, yt = 0, st = 50;
        std::sscanf(buf + 10, "%f %f %f %f %f %f", &x0, &x1, &z0, &z1, &yt, &st);
        if (st < 5) st = 5;
        std::fprintf(stderr, "floorgrid at %.3f f%u\n", f32(g_00575268), u32(render::g_video.frame));   // (b191: the script time and frame)
        const CollQuery2 sq = coll_query2();
        const CollHit2 sh = coll_hit2();
        for (float z = z0; z <= z1; z += st) {
            std::fprintf(stderr, "floorgrid z %.0f:", z);
            for (float x = x0; x <= x1; x += st) {
                CollQuery2& q = coll_query2();
                q._00 = 0x80000000u;
                q._20 = 0u;
                q.mask = 0x4d330042u;
                q.flags = 2u;
                q.report = nullptr;
                q._10[0] = 0u;
                q._10[1] = 0u;
                q._10[2] = 0u;
                q.data = 0u;
                const u32 hit = level_hit_segment2(u32(g_006b9ce8), engine::Vec4{x, yt, z, 1.0f},
                                                   engine::Vec4{x, yt - 3000.0f, z, 1.0f});
                if (hit) {
                    const u32 mat = coll_hit2().material;
                    const u32 sf = mat ? u32(*ptr<be<u32>>(mat + u32(g_00576838))) : 0u;
                    std::fprintf(stderr, " %.0f%s", f32(coll_hit2().point.y), (sf & 0x18) ? "c" : "");
                } else {
                    std::fprintf(stderr, " -");
                }
            }
            std::fprintf(stderr, "\n");
        }
        coll_query2() = sq;
        coll_hit2() = sh;
    } else if (std::strncmp(buf, "ceilgrid ", 9) == 0) {
        // (b193) "ceilgrid x0 x1 z0 z1 ybot step": the first surface above each grid point (3000 up from ybot), as
        // y/sf (the +0x258 surface flags in hex): ceilings and overhangs that floorgrid cannot see from above
        float x0 = 0, x1 = 0, z0 = 0, z1 = 0, yb = 0, st = 50;
        std::sscanf(buf + 9, "%f %f %f %f %f %f", &x0, &x1, &z0, &z1, &yb, &st);
        if (st < 5) st = 5;
        const CollQuery2 sq = coll_query2();
        const CollHit2 sh = coll_hit2();
        for (float z = z0; z <= z1; z += st) {
            std::fprintf(stderr, "ceilgrid z %.0f:", z);
            for (float x = x0; x <= x1; x += st) {
                CollQuery2& q = coll_query2();
                q._00 = 0x80000000u;
                q._20 = 0u;
                q.mask = 0x4d330042u;
                q.flags = 2u;
                q.report = nullptr;
                q._10[0] = 0u;
                q._10[1] = 0u;
                q._10[2] = 0u;
                q.data = 0u;
                if (level_hit_segment2(u32(g_006b9ce8), engine::Vec4{x, yb, z, 1.0f}, engine::Vec4{x, yb + 3000.0f, z, 1.0f})) {
                    const u32 mat = coll_hit2().material;
                    const u32 sf = mat ? u32(*ptr<be<u32>>(mat + u32(g_00576838))) : 0u;
                    std::fprintf(stderr, " %.0f/%x", f32(coll_hit2().point.y), sf);
                } else {
                    std::fprintf(stderr, " -");
                }
            }
            std::fprintf(stderr, "\n");
        }
        coll_query2() = sq;
        coll_hit2() = sh;
    } else if (std::strncmp(buf, "grapples", 8) == 0) {
        // every grapple point (0x58d7e0 +0xc ring, {next, prev, point}; +0 the active ring): its
        // instance's definition name, joint, world position (grapple_point_matrix2), reach (+8 data +0x24), view cone
        // (+0x28), flags (+0x10) and whether it is on the active ring
        auto gw = [](u32 a, u32 off) { return u32(*ptr<be<u32>>(a + off)); };
        for (const u32 head : {addr_of(g_0058d7e0), addr_of(g_0058d7e0) + 0xc})
        for (u32 n = gw(head, 0); n && n != head; n = gw(n, 0)) {
            const u32 pt = gw(n, 8);
            if (!pt) continue;
            const u32 in = gw(pt, 0);
            const u32 d = in ? gw(in, 0x1c) : 0u;
            const u32 data = gw(pt, 8);
            engine::Mat4 m{};
            if (in) grapple_point_matrix2(&m, pt);
            std::fprintf(stderr, "grapple ring +%x %08x [%s] joint %d at %.0f %.0f %.0f reach %.0f cone %.0f fl %08x active %u\n",
                         head - addr_of(g_0058d7e0), pt, d ? ptr<const char>(d + 8) : "?", s32(gw(pt, 0xc)), f32(m.m[12]), f32(m.m[13]),
                         f32(m.m[14]), data ? f32(*ptr<be<f32>>(data + 0x24)) : 0.0f,
                         data ? f32(*ptr<be<f32>>(data + 0x28)) : 0.0f, gw(pt, 0x10), grapple_point_active2(pt));
        }
    } else if (std::strncmp(buf, "fire ", 5) == 0) {   // "fire <name>[,<name>...]"
        for (const char* p = buf + 5; *p;) {
            const char* end = std::strchr(p, ',');
            const size_t len = end ? size_t(end - p) : std::strlen(p);
            each_script_obj([&](u32, LevelScriptObj* o) {
                const char* nm = o->name.get();
                if (!nm || std::strlen(nm) != len || strncasecmp(nm, p, len) != 0) return;
                std::fprintf(stderr, "script: fire %s at %.2f\n", nm, f32(g_00575268));
                script_timer_add2(addr_of(o), 0u, f32(g_00575268));
            });
            if (!end) break;
            p = end + 1;
        }
    }
}
}  // namespace gowc::game
