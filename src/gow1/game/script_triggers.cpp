// SuperMedo God of War Collection PC - decompiled GOW1: what the trigger types of the level script objects
// share (0x1a020, 0x21498, 0x22b98-0x23ce4): a trigger fires when its event comes (its message), it is
// enabled and its re-arm time has passed since it last fired; it then runs (a timed call of its `run`)
// after its delay. While its level is away the record keeps when it last fired (a SavedDelay, kind 0xf).
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/foe/actor_util.h"
#include "gow1/game/game_object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_handlers.h"
#include "gow1/mem/heap.h"

// not decompiled yet
extern "C" {
extern gowc::u8 g_0052bbc0[0x2c];                       // +0x28: the default re-arm time (f32)
}

namespace gowc::game {
u32 record_mark_instance(VisitedRecord* r, engine::Instance* in);   // behaviours.cpp 0xdc2c0

ScriptEntity* script_entity_find(u16 id, u16 node_id);

namespace {

using engine::kScriptBool;
using engine::kScriptFloat;
using engine::kScriptInt;

// the base parameters the triggers use
ScriptParam& rearm_param(LevelScriptObj* o) { return o->base[0]; }   // 0x78 float
ScriptParam& delay_param(LevelScriptObj* o) { return o->base[1]; }   // 0x80 float

u32 eval(LevelScriptObj* o, ScriptParam& p, u32 kind) {
    if (s32(p.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}

f32 as_f(u32 v) {
    f32 f;
    std::memcpy(&f, &v, 4);
    return f;
}

f32 script_time() { return g_script_entity_lists.time; }

}  // namespace

// A trigger's last firing time, kept in its level's record (list 2) while the level is away.
struct SavedDelay : SavedObj {
    be<f32> time;          // 0x0c
    be<u16> handler_id;    // 0x10
    be<u16> _12;           // 0x12
    be<u16> _14;           // 0x14
    u8 _16[2];
};
GOWC_SIZE(SavedDelay, 0x18);

namespace {

// @gow1 00360b68
void saved_delay_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360b38  (0x19120 inlined: back to pools[8])
// @gow1-inline 00019120
void saved_delay_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    mem::pool_free(g_script_entity_lists.pools[8].get(), o);
}
// @gow1 00360a54 @gow2-twin 003a703c
u32 saved_delay_kind(SavedObj*) { return 0xf; }
// @gow1 000db85c
u32 saved_delay_data_offset(SavedObj*) { return 0xc; }
// @gow1 00360a5c @gow2-twin 003a7044
u32 saved_delay_data_size(SavedObj*) { return 10; }

}  // namespace

void saved_obj_save(SavedObj*);
void saved_obj_load(SavedObj*);

const SavedObjVt g_saved_delay_vt = {   // @gow1 004d2be0 @gow2-twin 005121d0
    saved_delay_dtor, saved_delay_destroy, saved_delay_kind, saved_delay_data_offset, saved_delay_data_size,
    saved_obj_slot_14, saved_obj_slot_18,
    saved_obj_save, saved_obj_load, nullptr, nullptr, nullptr,
};

// @gow1 00019ff0
SavedDelay* saved_delay_alloc(u32) {
    return static_cast<SavedDelay*>(mem::pool_alloc(g_script_entity_lists.pools[8].get()));
}

// @gow1 000155e0 @gow2-twin 000149c8 @gow1 0001b37c @gow2-twin 0001ac64
void saved_delay_construct(SavedDelay* s, f32 time, u16 handler_id, u16 a, u16 b) {
    s->link.next = nullptr;
    s->link.prev = nullptr;
    s->vt = &g_saved_obj_vt;
    s->_14 = b;
    s->vt = &g_saved_delay_vt;
    s->handler_id = handler_id;
    s->time = time;
    s->_12 = a;
}

// @gow1 0001a020  a handler's time kept in its record (the one kept already updated, else a new one at the
// end of list 2)
void saved_delay_keep(f32 time, LevelScriptObj* h, u16 a, u16 b) {
    VisitedRecord& r = g_visited_records[s16(h->record)];
    ListHead& list = r.lists[2];
    const u16 id = h->id;
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* s = reinterpret_cast<SavedDelay*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (u16(s->handler_id) != id) continue;
        s->time = time;
        s->_12 = a;
        s->_14 = b;
        return;
    }
    SavedDelay* s = saved_delay_alloc(0x18);
    saved_delay_construct(s, time, id, a, b);
    ListHead* link = s ? &s->link : nullptr;
    ListHead* last = list.prev.get();
    list.prev = link;
    link->next = &list;
    link->prev = last;
    last->next = link;
}

// @gow1 00022b98  the re-arm time (a negative one: the default)
f32 trigger_rearm(LevelScriptObj* o) {
    f32 t = as_f(eval(o, rearm_param(o), kScriptFloat));
    if (double(t) < double(0.0f)) t = *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28);
    return t;
}

// @gow1 00021498  the delay before its run
f32 trigger_delay(LevelScriptObj* o) { return as_f(eval(o, delay_param(o), kScriptFloat)); }

// @gow1 00022f84  1: it may not fire now (disabled, or not re-armed); else it notes the time and gives 0
u32 trigger_blocked(LevelScriptObj* o, ScriptEntity*) {
    if (o->vt->enabled(o) != 0) {
        const f32 at = f32(o->fired_at) + trigger_rearm(o);
        if (at <= script_time()) {
            o->fired_at = script_time();
            return 0;
        }
    }
    return 1;
}

void trophy_watch_trigger(const char* object, const char* trigger);   // 0xfec44 trophy_watch.cpp

// @gow1 00023034  fired: its run after the delay (none while the script time restarts; at least 0.25 s while
// 0x53959c is set; 9.3 s for the two ledge animations); the trophy watch is told the entity's instance
// (its definition's name) fired it
void trigger_fire(LevelScriptObj* o, ScriptEntity* e) {
    const u32 blocked = trigger_blocked(o, e);
    static const bool ev_log = std::getenv("GOWC_EVLOG") != nullptr;   // port debug aid: the triggers that fire
    if (ev_log)
        std::fprintf(stderr, "firelog %s ent %d blocked %u%s at %.2f rearm %.2f t %.2f\n", o->name ? o->name.get() : "-",
                     e ? s32(u16(e->id)) : -1, blocked, blocked ? (level_script_obj_enabled(o) ? " (re-arm/count)" : " (disabled)") : "",
                     f32(o->fired_at), trigger_rearm(o), script_time());
    if (ev_log && blocked) {   // TEMP s69: why (the enabled code and, for a counted trigger, its limit and count)
        auto code_at = [o](s32 off) {
            static char buf[64];
            buf[0] = 0;
            if (off == -1) return static_cast<const char*>("-");
            const u8* p = ptr<const u8>(u32(o->code) + u32(off));
            char* w = buf;
            for (int i = 0; i < 16 && p[i] != 0x3a; ++i) w += std::snprintf(w, 4, "%02x ", p[i]);
            return static_cast<const char*>(buf);
        };
        std::fprintf(stderr, "s69why %s enabled code %d value %u [%s]", o->name ? o->name.get() : "-",
                     s32(o->enabled.code), u32(o->enabled.value), code_at(s32(o->enabled.code)));
        if (o->vt->enabled == enabled_counted) {
            const auto* p = reinterpret_cast<const ScriptParam*>(reinterpret_cast<const u8*>(o) + 0xa8);
            std::fprintf(stderr, " limit code %d value %d [%s] count %u", s32(p[0].code), s32(u32(p[0].value)),
                         code_at(s32(p[0].code)), u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0xf8)));
        }
        std::fprintf(stderr, "\n");
    }
    if (blocked) return;
    ScriptEntityLists& l = g_script_entity_lists;
    f32 d = trigger_delay(o);
    if (u32(l._fc) != 0) {
        d = 0.0f;
    } else if (u32(l._100) != 0 && d <= 0.25f) {
        d = 0.25f;
    }
    const char* name = o->name.get();
    // PS3 code, not a port hack (checked s105): 0x230d8 / 0x2318c strcmp the trigger's name (+0x54) with
    // "Ledge2-AnimForward" (0x47bc48) / "Ledge1-AnimForward" (0x47bc60) and load 9.3 from 0x4fae58, also
    // after the _fc / _100 cases above
    if (std::strcmp(name, "Ledge2-AnimForward") == 0 || std::strcmp(name, "Ledge1-AnimForward") == 0) d = 9.3f;
    script_timer_add(f32(double(d) + double(script_time())), o, e);
    if (e && e->instance) {
        auto* def = reinterpret_cast<const u8*>(e->instance->def.get());
        trophy_watch_trigger(reinterpret_cast<const char*>(def + 0xc), name);
    }
}

namespace {

// messages 7 / 8 of every trigger: its last firing kept while the level is away and given back
bool keep_or_restore(LevelScriptObj* o, void* from, s32 what) {
    if (what == 7) {
        if (f32(o->fired_at) > 0.0f && trigger_rearm(o) > 0.0f) saved_delay_keep(o->fired_at, o, 0, 0);
        return true;
    }
    if (what == 8) {
        o->fired_at = static_cast<SavedDelay*>(from)->time;
        return true;
    }
    return false;
}

// a ValueNode for a handler at the end of a polled list (pool_c4)
void poll_add(ListHead& list, LevelScriptObj* o) {
    auto* v = static_cast<ValueNode*>(mem::pool_alloc(g_script_entity_lists.pool_c4.get()));
    v->link.prev = nullptr;
    v->value = o;
    ListHead* last = list.prev.get();
    v->link.next = &list;
    v->link.prev = last;
    list.prev = &v->link;
    last->next = &v->link;
}
// ... out of it again
void poll_remove(ListHead& list, LevelScriptObj* o) {
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* v = reinterpret_cast<ValueNode*>(n);
        if (v->value.get() != o) continue;
        unlink(n);
        mem::pool_free(g_script_entity_lists.pool_c4.get(), v);
        return;
    }
}

// whether the entity is in the handler's frame of entities (0x159a4)
bool entity_names(const ScriptEntity* e, const LevelScriptObj* o);

}  // namespace

// @gow1 000159a4  an entity's slot names this handler (one of its 12 (instance, id) pairs)
bool entity_names_handler(const ScriptEntity* e, const LevelScriptObj* o) {
    for (int i = 0; i < 12; ++i)
        if (u32(e->_30[i]) == addr_of(o->instance.get()) && s16(u16(e->_60[i])) == s16(u16(o->rec_4a))) return true;
    return false;
}

namespace {
bool entity_names(const ScriptEntity* e, const LevelScriptObj* o) { return entity_names_handler(e, o); }
}  // namespace

// @gow1 0001f78c  the handler's world level is going (its kObjStateDestroy)
u32 handler_level_going(LevelScriptObj* o) {
    engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
    auto* level = static_cast<engine::ObjClass*>(c1->vt->slot_50(c1, o->instance.get()));
    return u16(reinterpret_cast<engine::NodeLevel*>(level)->parent->hdr.state) & engine::kObjStateDestroy;
}

// @gow1 0001a964  the handler's instance is kept in its record (0xdc2c0)
u32 handler_instance_kept(LevelScriptObj* o) {
    return record_mark_instance(&g_visited_records[s16(o->record)], o->instance.get());
}

// @gow1 00019ca0  a handler waiting for its level, by priority (0x7fffffff: at the end; else before the
// first with a larger one)
void pending_add(LevelScriptObj* o, s32 priority) {
    ScriptEntityLists& l = g_script_entity_lists;
    auto* p = static_cast<PendingObj*>(mem::pool_alloc(l.pools[13].get()));
    p->link.prev = nullptr;
    p->link.next = nullptr;
    p->obj = reinterpret_cast<ScriptObj*>(o);
    p->priority = priority;
    ListHead* at = &l.list_5394f8;
    if (priority != 0x7fffffff) {
        for (ListHead* n = l.list_5394f8.next.get(); n != &l.list_5394f8; n = n->next.get()) {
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

// the trigger types' messages

// @gow1 00022c18 @gow1 00022ce4 @gow1 00022db0  only keep / restore
void trigger_message(LevelScriptObj* o, void* from, s32 what) { keep_or_restore(o, from, what); }

// @gow1 00022e7c  0: a type-1 trigger sets its instance's +0xf0 to 2
void trigger_message_e7c(LevelScriptObj* o, void* from, s32 what) {
    if (what == 0) {
        if (u16(o->rec_4c) == 1) *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o->instance.get()) + 0xf0) = 2;
        return;
    }
    keep_or_restore(o, from, what);
}

// @gow1 00023ce4  fires on event 2 from an entity
void trigger_message_on2(LevelScriptObj* o, void* from, s32 what) {
    if (from && what == 2) {
        trigger_fire(o, static_cast<ScriptEntity*>(from));
        return;
    }
    keep_or_restore(o, from, what);
}

// @gow1 00023bdc  fires on event 4 from an entity
void trigger_message_on4(LevelScriptObj* o, void* from, s32 what) {
    if (from && what == 4) {
        trigger_fire(o, static_cast<ScriptEntity*>(from));
        return;
    }
    keep_or_restore(o, from, what);
}

// @gow1 000238a8  polled (list_539520) unless its mode is 1 or 5, waits for its level (priority 10000); on
// event 1 it fires by mode: 1 its instance kept, 2 the entity came from its instance, 3 any entity, 4 an
// entity naming it, 5 always
void trigger_message_on1(LevelScriptObj* o, void* from, s32 what) {
    ScriptEntityLists& l = g_script_entity_lists;
    auto* e = static_cast<ScriptEntity*>(from);
    if (what == 0) {
        if (u16(o->rec_4c) != 1 && u16(o->rec_4c) != 5) poll_add(l.list_539520, o);
        pending_add(o, 10000);
        return;
    }
    if (keep_or_restore(o, from, what)) return;
    if (what == 6 && !from) {
        poll_remove(l.list_539520, o);
        return;
    }
    if (what != 1) return;
    bool fire = false;
    switch (u16(o->rec_4c)) {
    case 1: fire = handler_instance_kept(o) != 0; break;
    case 2:
        fire = e && e->level && addr_of(static_cast<LevelScriptObj*>(e->level.get())->instance.get()) ==
                                    addr_of(o->instance.get());
        break;
    case 3: fire = e != nullptr; break;
    case 4: fire = e && entity_names(e, o); break;
    case 5: fire = true; break;
    default: break;
    }
    if (fire) trigger_fire(o, e);
}

// @gow1 000235f4  polled (list_539528) unless mode 1; on event 6 it fires by mode: 1 its level not going,
// 2 the entity came from its instance, 3 any entity, 4 an entity naming it
void trigger_message_on6(LevelScriptObj* o, void* from, s32 what) {
    ScriptEntityLists& l = g_script_entity_lists;
    auto* e = static_cast<ScriptEntity*>(from);
    if (what == 0) {
        if (u16(o->rec_4c) != 1) poll_add(l.list_539528, o);
        return;
    }
    if (keep_or_restore(o, from, what)) return;
    if (what == 6 && !from) {
        poll_remove(l.list_539528, o);
        return;
    }
    if (what != 6) return;
    bool fire = false;
    switch (u16(o->rec_4c)) {
    case 1: fire = handler_level_going(o) == 0; break;
    case 2:
        fire = e && e->level && addr_of(static_cast<LevelScriptObj*>(e->level.get())->instance.get()) ==
                                    addr_of(o->instance.get());
        break;
    case 3: fire = e != nullptr; break;
    case 4: fire = e && entity_names(e, o); break;
    default: break;
    }
    if (fire) trigger_fire(o, e);
}

namespace {
bool listener_matches(LevelScriptObj* o, ScriptEntity* e) {
    const u32 id = script_listener_id(reinterpret_cast<ScriptObj*>(o));
    return id == 0 || (e && u16(e->id) == id);
}
}  // namespace

// @gow1 000231a4  the game flow trigger (polled on list_539530): event 2 from its entity with its condition
// (+0xb8) true and re-armed asks the flow for 0xe; events 4 / 6 (from an entity) with the condition ask
// for -1; event 5 fires it by mode (2 an entity naming it, 3 an entity from its instance, 1 any)
void trigger_message_flow(LevelScriptObj* o, void* from, s32 what) {
    ScriptEntityLists& l = g_script_entity_lists;
    auto* e = static_cast<ScriptEntity*>(from);
    ScriptParam& cond = reinterpret_cast<ScriptParam*>(o + 1)[2];
    if (what == 0) {
        poll_add(l.list_539530, o);
        return;
    }
    if (what == 2) {
        if (!listener_matches(o, e)) return;
        if (eval(o, cond, kScriptInt) == 0) return;
        if (o->vt->enabled(o) == 0) return;
        if (script_time() < f32(o->fired_at) + trigger_rearm(o)) return;
        prompt_set(1, 0xe);
        return;
    }
    if (what == 4 || (what == 6 && from)) {
        if (!listener_matches(o, e)) return;
        if (eval(o, cond, kScriptInt) != 0) prompt_set(1, -1);
        return;
    }
    if (what == 6) {
        poll_remove(l.list_539530, o);
        return;
    }
    if (what != 5) {
        keep_or_restore(o, from, what);
        return;
    }
    const u32 id = script_listener_id(reinterpret_cast<ScriptObj*>(o));
    switch (s16(u16(o->rec_4c))) {
    case 2:
        if (!e || !entity_names(e, o)) return;
        if (id != 0 && u16(e->id) != id) return;
        break;
    case 3:
        if (!e || !e->level) return;
        if (addr_of(static_cast<LevelScriptObj*>(e->level.get())->instance.get()) != addr_of(o->instance.get()))
            return;
        break;
    case 1:
        if (id != 0 && (!e || u16(e->id) != id)) return;
        break;
    default:
        return;
    }
    trigger_fire(o, e);
}

}  // namespace gowc::game

namespace gowc::game {

namespace {
// the type of 0x4d1100: ten parameters, then how often it was let through (enabled_counted) and dropped
struct CountedTrigger : LevelScriptObj {
    ScriptParam p[10];   // 0xa8 [0] the most times it may fire (0 any), [2] the condition when its level is
                         //      in, [3] the condition when an entity drops
    be<u32> count;       // 0xf8
    be<u32> drops;       // 0xfc
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(CountedTrigger, count, 0xf8);
#pragma clang diagnostic pop
GOWC_SIZE(CountedTrigger, 0x100);
}  // namespace

// @gow1 00027080  the counted trigger: it waits for its level (at the end); when the level is in, an instance
// the record does not keep gets its script group back, else with its condition (+0xb8) it fires at once;
// each drop counts, and a drop from an entity with the other condition (+0xc0) fires it (at least 0.25 s);
// its last firing and both counts are kept while the level is away
void trigger_message_counted(LevelScriptObj* o, void* from, s32 what) {
    auto* t = static_cast<CountedTrigger*>(o);
    ScriptEntityLists& l = g_script_entity_lists;
    switch (what) {
    case 0:
        pending_add(o, 0x7fffffff);
        return;
    case 1:
        if (!handler_instance_kept(o)) {
            engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
            script_group_reclaim(static_cast<engine::InstanceLevel*>(c1->vt->slot_50(c1, o->instance.get())));
            return;
        }
        if (eval(o, t->p[2], kScriptBool) == 0) return;
        l._fc = u32(what);
        trigger_fire(o, static_cast<ScriptEntity*>(from));
        l._fc = 0u;
        return;
    case 6:
        t->drops = u32(t->drops) + 1;
        if (!from) return;
        if (eval(o, t->p[3], kScriptBool) == 0) return;
        l._100 = 1u;
        trigger_fire(o, static_cast<ScriptEntity*>(from));
        l._100 = 0u;
        return;
    case 7:
        if ((f32(o->fired_at) > 0.0f && trigger_rearm(o) > 0.0f) || s32(u32(t->count)) > 0)
            saved_delay_keep(o->fired_at, o, u16(u32(t->count)), u16(u32(t->drops)));
        return;
    case 8: {
        auto* s = static_cast<SavedDelay*>(from);
        o->fired_at = s->time;
        t->count = u16(s->_12);
        t->drops = u16(s->_14);
        return;
    }
    default:
        return;
    }
}

namespace {
// the type of 0x4d10d8: eleven parameters, then how often it fired (kept while its level is away)
struct CountedTrigger11 : LevelScriptObj {
    ScriptParam p[11];   // 0xa8 [7] keep its state anyway (int), [8] the condition when its level is in,
                         //      [9] the condition when an entity drops
    be<u32> count;       // 0x100
};
GOWC_SIZE(CountedTrigger11, 0x104);
}  // namespace

// @gow1 00028df8  as 0x27080 without the drop count: it waits for its level; when the level is in, an
// instance the record does not keep gets its script group back, else with its condition (+0xe8) it fires at
// once; a drop from an entity with the other condition (+0xf0) fires it (at least 0.25 s); its last firing
// and count are kept while the level is away when it was re-armed, or else when its +0xe0 says so
void trigger_message_counted11(LevelScriptObj* o, void* from, s32 what) {
    auto* t = static_cast<CountedTrigger11*>(o);
    ScriptEntityLists& l = g_script_entity_lists;
    switch (what) {
    case 0:
        pending_add(o, 0x7fffffff);
        return;
    case 1:
        if (!handler_instance_kept(o)) {
            engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
            script_group_reclaim(static_cast<engine::InstanceLevel*>(c1->vt->slot_50(c1, o->instance.get())));
            return;
        }
        if (eval(o, t->p[8], kScriptBool) == 0) return;
        l._fc = u32(what);
        trigger_fire(o, static_cast<ScriptEntity*>(from));
        l._fc = 0u;
        return;
    case 6:
        if (!from) return;
        if (eval(o, t->p[9], kScriptBool) == 0) return;
        l._100 = 1u;
        trigger_fire(o, static_cast<ScriptEntity*>(from));
        l._100 = 0u;
        return;
    case 7:
        if (!(f32(o->fired_at) > 0.0f && trigger_rearm(o) > 0.0f) && eval(o, t->p[7], kScriptInt) == 0) return;
        saved_delay_keep(o->fired_at, o, u16(u32(t->count)), 0);
        return;
    case 8: {
        auto* s = static_cast<SavedDelay*>(from);
        o->fired_at = s->time;
        t->count = u16(s->_12);
        return;
    }
    default:
        return;
    }
}

// @gow1 0001c844  an object polled every frame (list_539518) once its level is in (at the end of the waiting
// ones); out of the list when dropped
void polled_message(LevelScriptObj* o, void* from, s32 what) {
    ScriptEntityLists& l = g_script_entity_lists;
    if (what == 0) {
        poll_add(l.list_539518, o);
        pending_add(o, 0x7fffffff);
        return;
    }
    if (what == 6 && !from) poll_remove(l.list_539518, o);
}

}  // namespace gowc::game
