// SuperMedo God of War Collection PC - decompiled GOW1: the script entity system's frame (0x2645c, the
// class-4 handle callback made by script_entities_init) and the small pieces it uses.
#include "gow1/engine/pc_frames.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/script_handlers.h"
#include "gow1/render/video.h"
#include "gow1/game/game_object.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/coll_query.h"
#include "gow1/harness/harness_gow1.h"

// not decompiled yet
extern "C" {
extern gowc::bep<void> g_0053a6b4;              // the object handle table (level_loader.cpp)
extern gowc::u8 g_005615d0[0x784];              // the script handler tables (+0: count)

extern gowc::be<gowc::s32> g_0053b080;          // the game flow state (0xb: playing)
extern gowc::be<gowc::f32> g_0052b750;          // the frame's scaled step
extern gowc::be<gowc::u32> g_0053b118;
extern gowc::bep<void> g_00563984;              // the default level
extern gowc::be<gowc::f32> g_00563a08[4];       // the screen fade colour (rgb) and alpha
}

namespace gowc::game {

void instance_saved_children_release(engine::Instance* in);   // script_spawn.cpp 0x18f58

void handler_on_run(LevelScriptObj* o);   // below (also used by foe/spawn_handler.cpp)

namespace {

constexpr s32 kStatePlaying = 0xb;
constexpr u32 kCountdownDoneEvent = 0x41a;
constexpr u32 kCollAllMaterials = 0xff9ce00f;

// the default level's collision mask: +0x1054 is the mask in use, +0x1044 the one for script queries,
// +0x103c the normal one
be<u32>& level_word(u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(g_00563984.get()) + off); }

void coll_query_begin(bfn<s32()> report, void* owner, u32 extra) {
    level_word(0x1054) = u32(level_word(0x1044));
    engine::CollQuery& q = engine::g_coll_query;
    q._10[5] = extra;
    q._10[4] = addr_of(owner);
    q._00 = kCollAllMaterials;
    q.report = report;
    q.mask = 0;
    for (u32 i = 0; i < 4; ++i) q._10[i] = 0;
    q.flags = 0;
}
void coll_query_end() { level_word(0x1054) = u32(level_word(0x103c)); }

template <class T>
T* first(ListHead& h) { return reinterpret_cast<T*>(h.next.get()); }
template <class T>
T* next(T* n) { return reinterpret_cast<T*>(n->link.next.get()); }

void push_back(ListHead& head, ValueNode* n) {
    n->link.prev = nullptr;
    ListHead* last = head.prev.get();
    n->link.next = &head;
    head.prev = &n->link;
    n->link.prev = last;
    last->next = &n->link;
}

// free every ValueNode of a list and empty it
void free_values(ListHead& head) {
    ScriptEntityLists& l = g_script_entity_lists;
    for (ListHead* n = head.next.get(); n != &head;) {
        ListHead* nx = n->next.get();
        mem::pool_free(l.pool_c8.get(), n);
        n = nx;
    }
}

engine::Obj* first_child(engine::Instance* in, u32 cls);   // (below)
engine::Obj* next_child(engine::Obj* o);

be<s16> g_trigger_listener_next = -1;   // @gow1 0050502c trigger_listeners: the next handler's index

// @gow1 0001fbf8  the handlers listening on trigger `sub` of the trigger object `key` (an instance), one per
// call (first: from the start): its SCR_Entities class 4 child (+0x4c: the first handler's index in the low
// half, their count in the high half) names a range of its level's record's handlers; those whose trigger
// (+0x48) is `sub`. Null at the end.
ScriptObj* trigger_listeners(u32 key, s32 sub, s32 first) {
    ScriptEntityLists& l = g_script_entity_lists;
    if (first) {
        l.listeners_left = 0;
        g_trigger_listener_next = -1;
        engine::Obj* o = first_child(ptr<engine::Instance>(key), 4);
        for (; o; o = next_child(o)) {
            if (u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(o) + 0x30)) ==
                bfn<void(engine::C4Obj*)>::to_addr(scr_entities_release))
                break;
        }
        if (o) {
            const u32 range = *reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(o) + 0x4c);
            g_trigger_listener_next = s16(u16(range));
            l.listeners_left = u16(range >> 16);
            engine::ObjClass* c1 = g_006cffd0[1];
            auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(key)));
            l.listeners_record = visited_record_of(ptr<engine::ObjClass>(u32(*reinterpret_cast<const be<u32>*>(lvl + 0x88))));
        }
    }
    s16 next = g_trigger_listener_next;
    u16 left = l.listeners_left;
    for (; left != 0;) {
        LevelScriptObj* o = l.listeners_record->handlers.get()[s32(next)].get();
        --left;
        ++next;
        if (o && s32(s16(u16(*reinterpret_cast<const be<u16>*>(reinterpret_cast<u8*>(o) + 0x48)))) == s32(s16(sub))) {
            g_trigger_listener_next = next;
            l.listeners_left = left;
            return reinterpret_cast<ScriptObj*>(o);
        }
    }
    g_trigger_listener_next = next;
    l.listeners_left = left;
    return nullptr;
}

// @gow1 000158e0 @gow2-twin 00014cd8  an entity notes it is in trigger (key, sub) at stamp `now`: 0 when it already was (its
// stamp renewed), else 1 with the trigger in its first free slot of 12 (none free: slot -1, as the PS3 code
// does)
s32 entity_trigger_note(ScriptEntity* e, u32 key, s16 sub, u32 now) {
    s32 free_slot = -1;
    for (s32 i = 0; i < 12; ++i) {
        const u32 k = e->_30[i];
        if (k == key && s16(u16(e->_60[i])) == sub) {
            e->_78[i] = now;
            return 0;
        }
        if (free_slot < 0 && k == 0) free_slot = i;
    }
    u8* b = reinterpret_cast<u8*>(e);
    *reinterpret_cast<be<u32>*>(b + 0x78 + 4 * free_slot) = now;
    *reinterpret_cast<be<u32>*>(b + 0x30 + 4 * free_slot) = key;
    *reinterpret_cast<be<u16>*>(b + 0x60 + 2 * free_slot) = u16(sub);
    return 1;
}

// @gow1 0001ec08  the next trigger the entity has left (first: from its first slot): a slot whose stamp is
// not `now` (its key given out even when it is then passed over), whose instance and that instance's level are
// active; the slot freed, its trigger given out. 0 at the end.
s32 trigger_left(ScriptEntity* e, be<u32>* key, be<s16>* sub, u32 now, s32 first) {
    ScriptEntityLists& l = g_script_entity_lists;
    if (first) l.left_at = 0;
    else if (s32(l.left_at) > 11) return 0;
    for (;;) {
        const s32 i = l.left_at;
        const u32 k = e->_30[i];
        if (k != 0 && u32(e->_78[i]) != now) {
            *key = k;
            if (u16(*ptr<be<u16>>(k + 4)) & engine::kObjStateActive) {
                engine::ObjClass* c1 = g_006cffd0[1];
                auto* lvl = static_cast<const u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(k)));
                if (u16(*reinterpret_cast<const be<u16>*>(lvl + 8)) & 4) {
                    *sub = s16(u16(e->_60[i]));
                    e->_60[i] = 0xffff;
                    e->_30[i] = 0u;
                    l.left_at = i + 1;
                    return 1;
                }
            }
        }
        l.left_at = i + 1;
        if (i + 1 > 11) return 0;
    }
}

// @gow1 0001fef0  the trigger point query's report: the shape hit is trigger (its instance, the low half of
// its part); the first listener for the entity (any, or its id) has the entity note it, which stops here when
// it already was in it; each such listener told the entity is in (message 2) unless it is just spawning
s32 trigger_point_report() {
    auto* e = ptr<ScriptEntity>(u32(engine::g_coll_query._10[4]));
    const u32 key = addr_of(engine::g_coll_hit.instance.get());
    const s16 sub = s16(u16(u32(engine::g_coll_hit.part)));
    bool noted = false;
    for (ScriptObj* o = trigger_listeners(key, sub, 1); o; o = trigger_listeners(key, sub, 0)) {
        const u32 id = script_listener_id(o);
        if (id != 0 && u32(u16(e->id)) != id) continue;
        if (!noted) {
            noted = true;
            if (entity_trigger_note(e, key, sub, g_script_entity_lists.now) == 0) return engine::kCollContinue;
        }
        if (u32(g_script_entity_lists.spawning) == 0) o->vt->message(o, e, 2);
    }
    return engine::kCollContinue;
}

// @gow1 0001fdb0  the followed entity's sweep report: for the trigger the segment crossed, each listener
// for the entity (any, or its id) that the entity's slots do not name yet is told it went in and out
// (messages 2 and 4)
s32 followed_sweep_report() {
    auto* e = ptr<ScriptEntity>(u32(engine::g_coll_query._10[4]));
    const u32 key = addr_of(engine::g_coll_hit.instance.get());
    const s16 sub = s16(u16(u32(engine::g_coll_hit.part)));
    for (ScriptObj* o = trigger_listeners(key, sub, 1); o; o = trigger_listeners(key, sub, 0)) {
        const u32 id = script_listener_id(o);
        if (id != 0 && u32(u16(e->id)) != id) continue;
        if (entity_names_handler(e, reinterpret_cast<LevelScriptObj*>(o))) continue;
        o->vt->message(o, e, 2);
        o->vt->message(o, e, 4);
    }
    return engine::kCollContinue;
}

}  // namespace

// @gow1 0001f614  an entity ends: every polled listener (list_539528) for it (or for anyone) gets message 6,
// then, when the entity came from a level object (+0x24) and the level its instance lives in is not going
// (its +8 bit 2), that object too
void script_entity_end_notify(ScriptEntity* e) {
    ScriptEntityLists& l = g_script_entity_lists;
    for (ListHead* n = l.list_539528.next.get(); n != &l.list_539528; n = n->next.get()) {
        auto* o = reinterpret_cast<ScriptObj*>(reinterpret_cast<ValueNode*>(n)->value.get());
        const u32 id = script_listener_id(o);
        if (u16(e->id) == id || id == 0) o->vt->message(o, e, 6);
    }
    engine::Instance* in = e->instance.get();
    if (!in || !e->level) return;
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    const u8* level = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(lvl + 0x88)));
    if (u16(*reinterpret_cast<const be<u16>*>(level + 8)) & 2) return;
    auto* o = static_cast<ScriptObj*>(e->level.get());
    o->vt->message(o, e, 6);
}

namespace {

// one entity of an active group: its start/end flags and its triggers
void entity_frame(ScriptEntity* e) {
    ScriptEntityLists& l = g_script_entity_lists;
    u32 f = e->flags;
    if (f & kEntityStarting) e->flags = (f & ~kEntityStarting) | kEntityStarted;
    f = e->flags;
    engine::Instance* in = e->instance.get();
    if (!(f & kEntityFrozen) && !(f & kEntityEnding) && in && (u16(in->state) & engine::kObjStateActive)) {
        engine::Vec4 pos;
        script_entity_pos(&pos, e);
        coll_query_begin(trigger_point_report, e, 0);
        engine::level_hit_point(static_cast<engine::ObjClass*>(g_00563984.get()), pos);
        coll_query_end();
        be<u32> key;
        be<s16> sub;
        for (s32 first_trigger = 1; trigger_left(e, &key, &sub, l.now, first_trigger); first_trigger = 0) {
            for (s32 first_obj = 1;; first_obj = 0) {
                ScriptObj* o = trigger_listeners(key, s16(sub), first_obj);
                if (!o) break;
                const u32 id = script_listener_id(o);
                if (id == 0 || u16(e->id) == id) o->vt->message(o, e, 4);
            }
        }
    }
    f = e->flags;
    if (f & kEntityStarted) e->flags = f &= ~kEntityStarted;
    if (f & kEntityEnding) {
        script_entity_end_notify(e);
        e->flags = (u32(e->flags) & ~kEntityEnding) | kEntityDead;
    }
}

// the active groups' entities, then the followed entity's sweep (state playing only)
void groups_frame() {
    ScriptEntityLists& l = g_script_entity_lists;
    for (s32 i = 0;; ++i) {
        ListHead* list = script_group_list(i);
        if (!list) break;
        for (auto* g = reinterpret_cast<ScriptGroup*>(list->next.get()); &g->link != list; g = next(g)) {
            ScriptGroupOwner* owner = g->owner.get();
            if (!owner || !(u16(owner->flags) & 4)) continue;
            for (ScriptEntity* e = first<ScriptEntity>(g->entities);
                 reinterpret_cast<ListHead*>(e) != &g->entities;) {
                ScriptEntity* nx = next(e);
                l.current = e;
                if (u32(e->flags) & kEntityDead) {
                    if (u32(e->flags) & kEntityNoteDef) {
                        auto* n = static_cast<ValueNode*>(mem::pool_alloc(l.pool_c8.get()));
                        n->value = e->instance.get();
                        push_back(l.gone_defs, n);
                    }
                    unlink(&e->link);
                    script_entity_release(e);
                    script_entity_free(e);
                } else {
                    entity_frame(e);
                }
                e = nx;
            }
        }
    }
    if (ScriptEntity* e = l.followed.get()) {
        engine::Vec4 pos;
        script_entity_pos(&pos, e);
        if (u32(l.skip_follow) == 0) {
            coll_query_begin(followed_sweep_report, e, 0);
            engine::Vec4 from;
            for (int k = 0; k < 4; ++k) (&from.x)[k] = f32(l.followed_pos[k]);
            engine::level_hit_segment(static_cast<engine::ObjClass*>(g_00563984.get()), from, pos);
            coll_query_end();
        } else {
            l.skip_follow = 0;
        }
        for (int k = 0; k < 4; ++k) l.followed_pos[k] = f32((&pos.x)[k]);
    }
}

// the four script countdowns and the HUD timer they drive (state playing only)
void countdowns_frame() {
    ScriptVariables& v = g_script_variables;
    bool shown = false;
    {   // TEMP s77 (GOWC_LVLLOG): the countdowns, every 300 calls
        static const bool lg = std::getenv("GOWC_LVLLOG") != nullptr;
        static u32 n = 0;
        if (lg && n++ % 300 == 0)
            std::fprintf(stderr, "s77cd flags %x %x %x %x left %.2f total %.2f dt %.4f\n", v.countdown_flags[0],
                         v.countdown_flags[1], v.countdown_flags[2], v.countdown_flags[3], f32(v.countdown[0]),
                         f32(v.countdown_total[0]), f32(g_0052b750));
    }
    for (u32 i = 0; i < 4; ++i) {
        const u8 flags = v.countdown_flags[i];
        if (flags == 0) continue;
        const bool hold = harness::g_var_countdown_hold.get() != 0;   // port debug aid: GOWC_CD_HOLD=1 / countdown_hold, the countdowns stand still
        if (!(flags & kCountdownPaused) && !hold) v.countdown[i] = f32(v.countdown[i]) - f32(g_0052b750);
        const f32 left = v.countdown[i];
        if (left <= 0.0f) {
            v.countdown[i] = 0.0f;
            v.countdown_flags[i] = 0;
            v.countdown_total[i] = 0.0f;
            script_event_post(kCountdownDoneEvent, u32(i + 1), 0, 0, static_cast<engine::Instance*>(g_script_entity_lists.player.get()));
            continue;
        }
        if (!(flags & kCountdownShown)) continue;
        Game* g = g_game_statics.game.get();
        const s32 gone = s32(left * 100.0f / f32(v.countdown_total[i]) + 0.5f);
        const s32 value = 100 - gone;
        const s32 seconds = s32(left + 0.5f);
        u32 event = 0;
        if (u32(g->_1528[0]) == 0 && u32(g->_1528[1]) == 0 && u32(g->_1528[2]) == 0)
            event = s32(g_0053b080) == kStatePlaying ? 1 : 0;
        shown = true;
        if (u32(g->timer_shown) == event && s32(g->vars[kVarTimerValue]) == value &&
            s32(g->vars[kVarTimerSeconds]) == seconds)
            continue;
        g->vars[kVarTimerValue] = u32(value);
        g->vars[kVarTimerSeconds] = u32(seconds);
        g->timer_shown = event;
        g->vars[kVarTimerEvent] = event;
        game_prompts_redraw(g);
    }
    if (shown) return;
    Game* g = g_game_statics.game.get();
    if (u32(g->timer_shown) != 0 || u32(g->vars[kVarTimerValue]) != 0 || u32(g->vars[kVarTimerSeconds]) != 0) {
        g->timer_shown = 0;
        g->vars[kVarTimerEvent] = 0;
        g->vars[kVarTimerValue] = 0;
        g->vars[kVarTimerSeconds] = 0;
        game_prompts_redraw(g);
    }
}

// a handler's base parameter evaluated (when it has code) and kept
u32 base_param_eval(LevelScriptObj* o, ScriptParam& p, u32 kind) {
    if (s32(p.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}

// @gow1 00026370  its "may run" condition (+0x88, a bool)
s32 handler_may_run(LevelScriptObj* o) { return s32(base_param_eval(o, o->base[2], engine::kScriptBool)); }

// @gow1 00025a74  its string parameter (+0x98)
u32 handler_string(LevelScriptObj* o) { return base_param_eval(o, o->base[4], engine::kScriptString); }

// @gow1 000263dc  a timer's call: when its handler may run, the handler's run code, string, then
// obj->run(entity)
void timer_run(ScriptObj* o, ScriptEntity* e) {
    auto* h = reinterpret_cast<LevelScriptObj*>(o);
    if (handler_may_run(h) == 0) return;
    handler_on_run(h);
    handler_string(h);
    o->vt->run(o, e);
}

}  // namespace

// @gow1 0001d1b8  its "on run" code (+0x90, run for its side effects)
void handler_on_run(LevelScriptObj* o) { base_param_eval(o, o->base[3], engine::kScriptNone); }


// @gow1 0001a9a8  the entity's point in the world: its offset through the joint's world matrix (the model's
// joints brought up to date first)
engine::Vec4* script_entity_pos(engine::Vec4* out, const ScriptEntity* e) {
    const f32 x = e->offset[0], y = e->offset[1], z = e->offset[2], w = e->offset[3];
    engine::Model* m = e->instance->model.get();
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    const engine::Mat4& j = m->world_joints.get()[u16(e->joint)];
    be<f32>* o = &out->x;
    for (int c = 0; c < 4; ++c) {
        f32 t = y * f32(j.m[4 + c]);
        t = std::fmaf(x, j.m[c], t);
        t = std::fmaf(z, j.m[8 + c], t);
        o[c] = std::fmaf(w, j.m[12 + c], t);
    }
    return out;
}

// @gow1 0001d3b8  the entity id a listener waits for (0: any): its code at +0xa0 run once (-1: none), the
// value kept at +0xa4
u32 script_listener_id(ScriptObj* o) {
    u8* b = reinterpret_cast<u8*>(o);
    auto& at = *reinterpret_cast<be<s32>*>(b + 0xa0);
    auto& id = *reinterpret_cast<be<u32>*>(b + 0xa4);
    if (s32(at) != -1) {
        g_script_variables.eval_obj = o;
        auto* code = reinterpret_cast<be<u32>*>(b + 0x5c);
        id = engine::script_eval(code, u32(*code) + u32(s32(at)), 1);
    }
    return id;
}

// a script call queued for the frame (0x1c bytes, pool_64)
struct ScriptCall {
    ListHead link;         // 0x00 on calls
    be<u16> event;         // 0x08
    be<u32> arg;           // 0x0c
    be<u32> a, b;          // 0x10
    be<u32> target;        // 0x18 the handle of the instance's first object (0: none)
};
GOWC_SIZE(ScriptCall, 0x1c);

// @gow1 0001fab0  queues event for the scripts (only while there are script handlers); the target is the
// first object handle on the instance's +0xf4 list. An instance whose level's owner has state bit 2 sends
// nothing.
void script_event_post(u32 event, u32 arg, u32 a, u32 b, engine::Instance* in) {
    if (s32(*reinterpret_cast<be<s32>*>(g_005615d0)) == 0) return;
    u32 target = 0;
    if (in) {
        engine::ObjClass* c = g_006cffd0[1].get();
        u8* level = static_cast<u8*>(c->vt->slot_50(c, in));
        u8* owner = *reinterpret_cast<bep<u8>*>(level + 0x88);
        if (u32(*reinterpret_cast<be<u16>*>(owner + 8)) & 2) return;
        ListHead* list = reinterpret_cast<bep<ListHead>*>(reinterpret_cast<u8*>(in) + 0xf4)->get();
        if (list && list->next.get() != list)
            target = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(list->next.get()) + 8);
    }
    ScriptEntityLists& l = g_script_entity_lists;
    auto* c = static_cast<ScriptCall*>(mem::pool_alloc(l.pool_64.get()));
    c->link.prev = nullptr;
    c->target = target;
    c->event = u16(event);
    c->arg = arg;
    c->a = a;
    c->b = b;
    // onto the tail of calls
    ListHead* head = &l.calls;
    ListHead* last = head->prev.get();
    c->link.next = head;
    head->prev = &c->link;
    c->link.prev = last;
    last->next = &c->link;
}

// @gow1 00019df8  queues a call for the scripts with no target (a level script's own event)
void script_event_queue(u32 event, u32 arg, u32 a, u32 b) {
    ScriptEntityLists& l = g_script_entity_lists;
    auto* c = static_cast<ScriptCall*>(mem::pool_alloc(l.pool_64.get()));
    c->link.prev = nullptr;
    c->target = 0;
    c->event = u16(event);
    c->arg = arg;
    c->a = a;
    c->b = b;
    ListHead* head = &l.calls;
    ListHead* last = head->prev.get();
    c->link.next = head;
    l.calls.prev = &c->link;
    c->link.prev = last;
    last->next = &c->link;
}

// @gow1 00020a5c  a queued call run: its target's entity becomes the current one, and every object of
// list_539530 whose event (its code at +0xa8, run while that is not -1; the value kept at +0xac) is the
// call's gets the call's values at +0x60 and message 5
void script_call_run(ListHead* n) {
    auto* call = reinterpret_cast<ScriptCall*>(n);
    const u32 h = call->target;
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    void* in = nullptr;
    if (u32(*ptr<be<u32>>(e)) == h) in = ptr<void>(u32(*ptr<be<u32>>(e + 4)));
    ScriptEntity* ent = script_entity_of(in);
    ScriptEntityLists& l = g_script_entity_lists;
    l.current = ent;
    for (ListHead* p = l.list_539530.next.get(); p != &l.list_539530; p = p->next.get()) {
        auto* o = reinterpret_cast<ScriptObj*>(reinterpret_cast<ValueNode*>(p)->value.get());
        u8* b = reinterpret_cast<u8*>(o);
        auto& at = *reinterpret_cast<be<s32>*>(b + 0xa8);
        auto& id = *reinterpret_cast<be<u32>*>(b + 0xac);
        if (s32(at) != -1) {
            g_script_variables.eval_obj = o;
            auto* code = reinterpret_cast<be<u32>*>(b + 0x5c);
            id = engine::script_eval(code, u32(*code) + u32(s32(at)), 1);
        }
        if (u32(id) != u32(call->event)) continue;
        static const bool ev_log = std::getenv("GOWC_EVLOG") != nullptr;   // port debug aid: the calls a script takes
        if (ev_log)
            std::fprintf(stderr, "evlog f%u ev %x arg %x a %x b %x target %08x ent %d obj %08x %s\n",
                         u32(render::g_video.frame), u32(call->event), u32(call->arg), u32(call->a), u32(call->b), h,
                         ent ? s32(u16(ent->id)) : -1, addr_of(o),
                         reinterpret_cast<LevelScriptObj*>(o)->name ? reinterpret_cast<LevelScriptObj*>(o)->name.get() : "-");
        *reinterpret_cast<be<u32>*>(b + 0x60) = u32(call->arg);
        *reinterpret_cast<be<u32>*>(b + 0x64) = u32(call->a);
        *reinterpret_cast<be<u32>*>(b + 0x68) = u32(call->b);
        o->vt->message(o, ent, 5);
    }
}

namespace {
// the level an instance (by its handle-table object) lives in, as its class 1 manager says (+0x88: the level)
u8* instance_level(u32 obj) {
    engine::ObjClass* c = g_006cffd0[1].get();
    return static_cast<u8*>(c->vt->slot_50(c, ptr<engine::ObjHdr>(obj)));
}
bool lives_in(u32 obj, engine::ObjClass* level) {
    return u32(*reinterpret_cast<be<u32>*>(instance_level(obj) + 0x88)) == addr_of(level);
}
}  // namespace

// @gow1 00020dbc  an entity's twelve instance slots (+0x30) that live in the level emptied (+0x60: 0xffff)
void script_entity_forget_level(ScriptEntity* e, engine::ObjClass* level) {
    for (u32 i = 0; i < 12; ++i) {
        const u32 in = e->_30[i];
        if (!in || !lives_in(in, level)) continue;
        e->_30[i] = 0;
        e->_60[i] = 0xffff;
    }
}

// @gow1 00020ea8 @gow2-open 00021ca0  every entity of every group in use forgets the level
void script_groups_forget_level(engine::ObjClass* level) {
    for (s32 i = 0;; ++i) {
        ListHead* list = script_group_list(i);
        if (!list) return;
        for (ListHead* g = list->next.get(); g != list; g = g->next.get()) {
            ListHead* ents = &reinterpret_cast<ScriptGroup*>(g)->entities;
            for (ListHead* n = ents->next.get(); n != ents; n = n->next.get())
                script_entity_forget_level(reinterpret_cast<ScriptEntity*>(n), level);
        }
    }
}

// @gow1 00021338  the scripts let go of a level going away: the entities forget it, the queued calls whose
// target lives in it are dropped, then the level's script handlers (0xdd034)
void script_level_release(engine::ObjClass* level) {
    script_groups_forget_level(level);
    ScriptEntityLists& l = g_script_entity_lists;
    ListHead* head = &l.calls;
    for (ListHead* n = head->next.get(); n != head;) {
        ListHead* next = n->next.get();
        const u32 h = reinterpret_cast<ScriptCall*>(n)->target;
        const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
        const u32 obj = *ptr<be<u32>>(e + 4);
        if (u32(*ptr<be<u32>>(e)) == h && obj && lives_in(obj, level)) {
            unlink(n);
            mem::pool_free(l.pool_64.get(), n);
        }
        n = next;
    }
    level_records_release(level);
}

// @gow1 0001d424  a new entity's triggers: the default level's trigger shapes at its point are reported
// (trigger_point_report) while 0x539568 says "spawning", then every listener of list_539520 waiting for it (or for
// anyone) gets message 1
void script_entity_spawn_triggers(ScriptEntity* e) {
    ScriptEntityLists& l = g_script_entity_lists;
    l.spawning = 1;
    coll_query_begin(trigger_point_report, e, 0);
    engine::Vec4 pos;
    script_entity_pos(&pos, e);
    engine::level_hit_point(static_cast<engine::ObjClass*>(g_00563984.get()), pos);
    coll_query_end();
    l.spawning = 0;
    for (ListHead* n = l.list_539520.next.get(); n != &l.list_539520; n = n->next.get()) {
        auto* o = reinterpret_cast<ScriptObj*>(reinterpret_cast<ValueNode*>(n)->value.get());
        const u32 id = script_listener_id(o);
        if (u16(e->id) == id || id == 0) o->vt->message(o, e, 1);
    }
}

// @gow1 000187d8
void script_set_4154(f32 v) { g_script_variables._4154 = v; }

// @gow1 00018fd0
void script_group_free(ScriptGroup* g) { mem::pool_free(g_script_entity_lists.pools[1].get(), g); }

// @gow1 0001b100  every group of the list freed with its entities (an entity's instance at +0x18 gets the
// script callback back, or none when its +0x24 is 0); the group's owner level loses its callback
void script_groups_destroy(ListHead* head) {
    for (ListHead* n = head->next.get(); n != head;) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        n = n->next.get();
        ListHead* sub = &g->entities;
        for (ListHead* m = sub->next.get(); m != sub;) {
            auto* e = reinterpret_cast<ScriptEntity*>(m);
            m = m->next.get();
            const u8* eb = reinterpret_cast<const u8*>(e);
            const u32 inst = *reinterpret_cast<const be<u32>*>(eb + 0x18);
            if (inst) {
                const bool keep = u32(*reinterpret_cast<const be<u32>*>(eb + 0x24)) != 0;
                engine::instance_set_callback(ptr<engine::Instance>(inst), keep ? script_instance_callback : nullptr, 0);
            }
            script_entity_release(e);
            script_entity_free(e);
        }
        init(sub);
        if (ScriptGroupOwner* o = g->owner.get())
            engine::instance_level_set_callback(reinterpret_cast<engine::InstanceLevel*>(o), 0, 0);
        script_group_free(g);
    }
    init(head);
}

namespace {
void free_nodes(ListHead* head, mem::Pool* pool) {
    for (ListHead* n = head->next.get(); n != head;) {
        ListHead* next = n->next.get();
        mem::pool_free(pool, n);
        n = next;
    }
    head->prev = head;
    head->next = head;
}
}  // namespace

// @gow1 0001cf38  the script lists emptied: the four lists of pool_c4, the pending objects, the gone levels,
// the timers, the queued calls; each gone def is handed back to its level first
void script_lists_clear() {
    ScriptEntityLists& l = g_script_entity_lists;
    free_nodes(&l.list_539518, l.pool_c4.get());
    free_nodes(&l.list_539520, l.pool_c4.get());
    free_nodes(&l.list_539528, l.pool_c4.get());
    free_nodes(&l.list_539530, l.pool_c4.get());
    free_nodes(&l.list_5394f8, l.pools[13].get());
    free_nodes(&l.gone_levels, l.pool_c8.get());
    ListHead& timers = g_script_variables.timers;
    for (ListHead* n = timers.next.get(); n != &timers;) {
        ListHead* next = n->next.get();
        mem::pool_free(l.pools[12].get(), n);
        n = next;
    }
    timers.next = &timers;
    timers.prev = &timers;
    free_nodes(&l.calls, l.pool_64.get());
    for (ListHead* n = l.gone_defs.next.get(); n != &l.gone_defs;) {
        ListHead* next = n->next.get();
        engine::instance_def_release(reinterpret_cast<ValueNode*>(n)->value.get());
        mem::pool_free(l.pool_c8.get(), n);
        n = next;
    }
    l.gone_defs.prev = &l.gone_defs;
    l.gone_defs.next = &l.gone_defs;
}

// @gow1 00019000
void script_entity_free(ScriptEntity* e) { mem::pool_free(g_script_entity_lists.pools[2].get(), e); }

// @gow1 00015814  timers stop naming the entity; its object is released
void script_entity_release(ScriptEntity* e) {
    ListHead& timers = g_script_variables.timers;
    if (s32(e->timer_refs) != 0)
        for (ListHead* n = timers.next.get(); n != &timers; n = n->next.get()) {
            auto* t = reinterpret_cast<ScriptTimer*>(n);
            if (t->entity.get() == e) t->entity = nullptr;
        }
    if (ScriptObj* o = e->obj.get()) o->vt->release(o);
}

// @gow1 000186ec  the screen fade: colour and alpha to 0x563a08 each frame
void script_fade_update() {
    ScriptVariables& v = g_script_variables;
    const u32 mode = v.fade_mode;
    if (mode == 0) return;
    const s32 frames = v.fade_frames;
    const s32 frame = v.fade_frame;
    // PC: at an unlocked frame rate the fade counts 60 Hz frames of game time (the part frame kept here); locked,
    // one a frame as on the PS3
    static f32 part = 0.0f;
    static s32 expect = -1;   // the count this left; another one: a new fade
    if (frame != expect) part = 0.0f;
    f32 alpha = frames == 0 ? 1.0f : (f32(frame) + part) / f32(frames);
    part += engine::g_pc_frames;
    const s32 adv = s32(part);
    part -= f32(adv);
    v.fade_frame = frame + adv;
    expect = frame + adv;
    if (mode != 1) alpha = 1.0f - alpha;
    g_00563a08[3] = alpha;
    g_00563a08[0] = f32(v.fade_rgb[0]);
    g_00563a08[1] = f32(v.fade_rgb[1]);
    g_00563a08[2] = f32(v.fade_rgb[2]);
    if (frames >= frame + adv) return;
    if (mode == 2) v.fade_mode = 0;
    expect = -1;
    v.fade_frame = 0;
    v.fade_frames = 0;
}

// @gow1 0002645c  the script entity system's frame
void script_entities_frame() {
    ScriptEntityLists& l = g_script_entity_lists;
    ScriptVariables& v = g_script_variables;
    l.now = u32(render::g_video.frame);
    if (s32(g_0053b080) == kStatePlaying) l.time = f32(g_0052b750) + f32(l.time);

    auto* player = static_cast<engine::Instance*>(l.player.get());
    if (player && (u32(player->flags) & 8)) {
        const u32 until = l.player_flag8_until;
        if (until != 0 && until < u32(l.now)) {
            l.player_flag8_until = 0;
            engine::instance_clear_flags(player, 8);
        }
    }

    // the defs of entities removed last frame
    l.current = nullptr;
    for (ListHead* n = l.gone_defs.next.get(); n != &l.gone_defs;) {
        ListHead* nx = n->next.get();
        engine::instance_def_release(reinterpret_cast<ValueNode*>(n)->value.get());
        mem::pool_free(l.pool_c8.get(), n);
        n = nx;
    }
    init(&l.gone_defs);

    // levels that went away: the objects waiting for them are told, then dropped
    if (l.gone_levels.next.get() != &l.gone_levels) {
        for (PendingObj* p = first<PendingObj>(l.list_5394f8); &p->link != &l.list_5394f8;) {
            PendingObj* nx = next(p);
            ScriptObj* o = p->obj.get();
            const u32 level = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x58);
            bool gone = false;
            for (ListHead* n = l.gone_levels.next.get(); n != &l.gone_levels; n = n->next.get())
                if (addr_of(reinterpret_cast<ValueNode*>(n)->value.get()) == level) {
                    gone = true;
                    break;
                }
            if (gone) {
                if (u32(l.restart) != 0) {
                    l.time = f32(l.restart_time);
                    script_set_4154(l.restart_time);
                }
                p->obj->vt->message(p->obj.get(), nullptr, 1);
                unlink(&p->link);
                mem::pool_free(l.pools[13].get(), p);
            }
            p = nx;
        }
        if (u32(l.restart) != 0) {
            l.time = f32(l.restart_time);
            l.restart = 0;
            script_set_4154(l.restart_time);
            save_snapshot_restore();
            ScriptEntity* pe = script_entity_of(l.player.get());
            pe->flags = u32(pe->flags) & ~kEntityFrozen;
        }
        if (u32(s32(g_checkpoint_load_step)) != 0) g_0053b118 = 0;
        free_values(l.gone_levels);
        init(&l.gone_levels);
    }

    if (s32(g_0053b080) == kStatePlaying) groups_frame();

    // queued calls, then the timers that are due; a timer may queue more calls (up to 10 rounds)
    ListHead* calls = &l.calls;
    for (s32 round = 0;; ++round) {
        l.current = nullptr;
        for (ListHead* n = calls->next.get(); n != calls;) {
            ListHead* nx = n->next.get();
            script_call_run(n);
            mem::pool_free(l.pool_64.get(), n);
            n = nx;
        }
        init(calls);
        ListHead& timers = v.timers;
        for (ListHead* n = timers.next.get(); n != &timers;) {
            auto* t = reinterpret_cast<ScriptTimer*>(n);
            if (f32(t->time) > f32(l.time)) break;
            unlink(n);
            l.current = t->entity.get();
            timer_run(t->obj.get(), t->entity.get());
            if (ScriptEntity* e = t->entity.get()) e->timer_refs = s32(e->timer_refs) - 1;
            mem::pool_free(l.pools[12].get(), t);
            n = timers.next.get();
        }
        l.current = nullptr;
        if (calls->next.get() == calls || round == 9) break;
    }

    if (s32(g_0053b080) == kStatePlaying) countdowns_frame();
    script_fade_update();
}

// @gow1 000209a4  the player's script entity dropped: unlinked, released and freed, the instance's callback
// cleared, its children and its level's entity table told; no player and nothing followed
void script_player_drop() {
    auto& l = g_script_entity_lists;
    if (!l.player) return;
    ScriptEntity* e = script_entity_of(l.player.get());
    unlink(&e->link);
    script_entity_release(e);
    script_entity_free(e);
    engine::instance_set_callback(static_cast<engine::Instance*>(l.player.get()), nullptr, 0);
    instance_saved_children_release(static_cast<engine::Instance*>(l.player.get()));
    engine::instance_def_release(l.player.get());
    l.followed = nullptr;
    l.player = nullptr;
}


// =========================================================================================================
// a level's saved state: what its script handlers' instances and timers were when the level went


// @gow1 000187e4  an instance's save mode: 1 (flag 0x400), 2 (flag 0x800), else 0
s32 instance_save_mode(const engine::Instance* in) {
    const u32 f = in->flags;
    if (f & 0x400) return 1;
    return s32(((f >> 11) & 1) << 1);
}

// @gow1 00018808  an instance's save mode set (1: flag 0x400, 2: flag 0x800, else none)
void instance_set_save_mode(engine::Instance* in, s32 mode) {
    const u32 f = u32(in->flags) & ~0xc00u;
    in->flags = f;
    if (mode == 1) in->flags = f | 0x400;
    else if (mode == 2) in->flags = f | 0x800;
}

// @gow1 00019fc0  (the size argument is not used)
SavedTimer* saved_timer_alloc(u32) {
    return static_cast<SavedTimer*>(mem::pool_alloc(g_script_entity_lists.pools[7].get()));
}

// @gow1 0001a16c  (the size argument is not used)
SavedInstance* saved_instance_alloc(u32) {
    return static_cast<SavedInstance*>(mem::pool_alloc(g_script_entity_lists.pools[9].get()));
}

// @gow1 00015614 @gow2-twin 000149fc @gow1 0001b348 @gow2-twin 0001ac30
void saved_timer_construct(SavedTimer* s, f32 time, u16 handler_id, u16 entity_id, u16 node_id) {
    s->link.next = nullptr;
    s->link.prev = nullptr;
    s->vt = &g_saved_obj_vt;
    s->time = time;
    s->vt = &g_saved_timer_vt;
    s->handler_id = handler_id;
    s->entity_id = entity_id;
    s->node_id = node_id;
}

// @gow1 00015574 @gow2-twin 0001495c @gow1 0001b3b0 @gow2-twin 0001ac98
void saved_instance_construct(SavedInstance* s, f32 scale, f32 anim_time, f32 anim_rate, u16 node_id,
                              u16 stopped, u32 joints, u8 anim_paused, s16 clip, u32 anim_flags, u32 sounds) {
    s->link.next = nullptr;
    s->link.prev = nullptr;
    s->vt = &g_saved_obj_vt;
    s->clip = clip;
    s->sounds = sounds;
    s->vt = &g_saved_instance_vt;
    s->anim_flags = anim_flags;
    s->node_id = node_id;
    s->stopped = stopped;
    s->joints = joints;
    s->anim_paused = anim_paused;
    s->anim_time = anim_time;
    s->anim_rate = anim_rate;
    s->scale = u8(s32(scale * 255.0f));   // (fctiwz: truncated, the low byte kept)
}

namespace {
void push_back(ListHead& head, SavedObj* o) {
    ListHead* n = o ? &o->link : nullptr;
    ListHead* last = head.prev.get();
    head.prev = n;
    n->next = &head;
    n->prev = last;
    last->next = n;
}
}  // namespace

// @gow1 00018d6c  the index (in the player's definition) of the clip its first busy channel runs (-1: none)
s32 anim_player_clip(engine::Obj* anim) {
    for (u32 layer = 0; layer != 0xf; ++layer) {
        u8* ch = engine::anim_player_channel(anim, layer);
        if (!ch) continue;
        u8* busy = engine::anim_first_busy(ch);
        if (!busy) continue;
        const u8* def = reinterpret_cast<const u8*>(anim->def.get());
        auto word = [](const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); };
        const u32 target = word(busy, 0x3c);
        const s32 count = s32(word(def, 0x14));
        const u32 banks = *reinterpret_cast<const be<u16>*>(def + 0x12);
        for (s32 i = 0; i < count; ++i) {
            // the i-th clip: the banks (+0x18, +0x1c, ... offsets from the definition) hold +0xc clips each
            u32 clip = 0;
            u32 k = u32(i);
            for (u32 b = 0; b < banks; ++b) {
                const u8* bank = def + word(def, 0x18 + 4 * b);
                const u32 n = word(bank, 0xc);
                if (k < n) {
                    if (!(word(bank, 8) & 0x20000)) clip = addr_of(bank) + word(bank, 0x30 + 4 * k);
                    break;
                }
                k -= n;
            }
            if (clip == target) return i;
        }
    }
    return -1;
}

}  // namespace gowc::game
namespace gowc::game {

namespace {
// the classes whose children's activity goes into SavedInstance::stopped (0x4744f0), and those whose first
// child gives the scale (0x474510)
constexpr u32 kStoppedClasses[] = {0x1c, 0xf, 0x1e, 0x27, 0x1a, 0x17, 4};
constexpr u32 kScaleClasses[] = {0x1c, 0xf, 0x27};

engine::Obj* first_child(engine::Instance* in, u32 cls) {
    void* link = in->children[engine::child_slot(cls)].get();
    return link ? engine::obj_from_link(link) : nullptr;
}
engine::Obj* next_child(engine::Obj* o) {
    engine::Obj* l = o->sibling.get();
    return l ? engine::obj_from_link(l) : nullptr;
}
}  // namespace

// @gow1 0001a19c  an instance's state kept in the record (list 1, replacing what was kept for it), when
// anything about it is not as the level starts it
void instance_state_save(VisitedRecord* r, engine::Instance* in) {
    ListHead& list = r->lists[1];
    const u16 node_id = reinterpret_cast<const engine::InstanceDef*>(in->def.get())->node_id;
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* s = reinterpret_cast<SavedInstance*>(n ? reinterpret_cast<u8*>(n) - 4 : nullptr);
        if (u16(s->node_id) != node_id) continue;
        unlink(&s->link);
        s->vt->destroy(s);
        break;
    }

    u32 stopped = 0;
    for (u32 i = 0; i < 7; ++i) {
        const u32 cls = kStoppedClasses[i];
        for (engine::Obj* o = first_child(in, cls); o; o = next_child(o)) {
            if (cls == 4 &&
                u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(o) + 0x30)) ==
                    bfn<void(engine::C4Obj*)>::to_addr(scr_entities_release))
                continue;   // SCR_Entities' own class 4 object
            if (!(u16(o->state) & engine::kObjStateActive)) {
                stopped |= 1u << i;
                break;
            }
        }
    }
    // class 17's children (not active): the state of the object at +0x48
    for (engine::Obj* o = first_child(in, 17); o; o = next_child(o)) {
        if (u16(o->state) & engine::kObjStateActive) continue;
        void* m = ptr<void>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(o) + 0x48)));
        const s32 st = engine::vcall<s32>(m, 2);
        if (st == 1) stopped |= 0x200;
        else if (st == 2) stopped |= 0x400;
        else if (st == 3) stopped |= 0x800;
        else if (st == 0) stopped |= 0x100;
    }

    u32 joints = 0xffffffffu;
    engine::Model* model = in->model.get();
    const auto* jf = reinterpret_cast<const bep<be<u32>>*>(reinterpret_cast<const u8*>(model) + 0x54);
    if (const be<u32>* flags = jf->get()) {
        u32 n = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(model) + 0x5c);
        if (n > 0x20) n = 0x20;
        for (u32 j = 0; j < n; ++j)
            if (u32(flags[j]) == 0) joints &= ~(1u << j);
    }

    f32 scale = 1.0f;
    for (u32 cls : kScaleClasses) {
        if (engine::Obj* o = first_child(in, cls)) {
            scale = *reinterpret_cast<const be<f32>*>(reinterpret_cast<u8*>(o) + 0xbc);
            break;
        }
    }

    u32 anim_paused = 0;
    s32 clip = -1;
    f32 anim_time = 0.0f;
    f32 anim_rate = 0.0f;
    u32 anim_flags = 0;
    engine::Obj* anim = first_child(in, engine::kClassAnim);
    if (anim) {
        // s105: the PS3 keeps state bit 0x4 (active; rldicl r19, r0, 0x3e, 0x3f at 0x1a4f8), not 0x2 - with 0x2
        // a running animation came back deactivated (pand04e's hanging ledges stood still after a restart)
        anim_paused = (u16(anim->state) >> 2) & 1;
        anim_time = engine::anim_player_time(anim);
        const f32 step = g_0052b750;
        anim_rate = (step * f32(*reinterpret_cast<const be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c))) / step;
        anim_flags = engine::anim_player_flags(anim);
        clip = anim_player_clip(anim);
    }

    // its sounds (class 0x1a, up to 13): each one's mode (0 when its sound does not loop), base 5
    u32 sounds = 0;
    s32 count = 0;
    for (engine::Obj* o = first_child(in, 0x1a); o;) {
        u8* ob = reinterpret_cast<u8*>(o);
        u32 mode = *reinterpret_cast<const be<u32>*>(ob + 0x9c);
        if (mode - 1 <= 3) {
            const u32 snd = *reinterpret_cast<const be<u32>*>(ob + 0x88 + 4 * mode);
            if (snd && !engine::sound_loops(ptr<engine::ObjDef>(snd))) mode = 0;
        }
        sounds = mode + sounds * 5;
        const bool last = count == 0xc;
        ++count;
        if (last) break;
        o = next_child(o);
    }

    if (u16(stopped) == 0 && joints == 0xffffffffu && scale == 1.0f && !anim && count == 0) return;
    SavedInstance* s = saved_instance_alloc(sizeof(SavedInstance));
    saved_instance_construct(s, scale, anim_time, anim_rate, node_id, u16(stopped), joints, u8(anim_paused),
                             s16(clip), anim_flags, sounds);
    push_back(r->lists[1], s);
}

// @gow1 0001b018  the handlers' instances in save mode 2 kept again (mode 1, their state saved; once each)
void level_handlers_keep_instances(VisitedRecord* r) {
    engine::Instance* last = nullptr;
    for (s32 i = 0; i < s32(u16(r->handler_count)); ++i) {
        LevelScriptObj* o = r->handlers.get()[i].get();
        if (!o) continue;
        engine::Instance* in = o->instance.get();
        if (!in || in == last) continue;
        last = in;
        if (instance_save_mode(in) == 2) {
            instance_set_save_mode(in, 1);
            instance_state_save(r, in);
        }
    }
}

namespace {
void write_word(u32 v) {
    be<u32> w = v;
    stream_write(&w, 4);
}

// @gow1 0001ce5c  the GlobalData variables: the counts, the record index, the named entries, the strings
void global_vars_save() {
    ScriptVariables& v = g_script_variables;
    write_word(u32(s32(v.global_next)));
    write_word(u32(s32(v.global_count)));
    stream_write(v.global_index, u32(s32(v.global_next) * 2));
    stream_write(v.globals, u32(s32(v.global_count) * 0x1c));
    stream_write(v.global_strings, 0x100);
}

// @gow1 0001ce04  the LevelData variables
void level_vars_save() {
    ScriptVariables& v = g_script_variables;
    write_word(u32(s32(v.level_next)));
    stream_write(v.levels, u32(s32(v.level_next) * 8));
}

// @gow1 0001cd3c  the screen fade
void fade_save() {
    ScriptVariables& v = g_script_variables;
    for (const auto& c : v.fade_rgb) stream_write(&c, 4);
    write_word(u32(s32(v.fade_frame)));
    write_word(u32(s32(v.fade_frames)));
    write_word(u32(v.fade_mode));
}
}  // namespace

// @gow1 0001cf0c @gow2-open 0001d008 @gow2-open 0001d154  the script variables saved
void script_vars_save() {
    global_vars_save();
    level_vars_save();
    fade_save();
}

namespace {
// @gow1 0001cc14  the GlobalData variables read back: the record index emptied (-1), every entry cleared
// (value, default, name, type, has-default), then the counts, the index, the entries and the strings
void global_vars_load() {
    ScriptVariables& v = g_script_variables;
    for (auto& i : v.global_index) i = s16(-1);
    for (GlobalVar& g : v.globals) {
        g.name[0] = 0;
        g.has_initial = 0;
        g.value = 0;
        g.initial = 0;
        g.type = 0;
    }
    stream_read(&v.global_next, 4);
    stream_read(&v.global_count, 4);
    stream_read(v.global_index, u32(s32(v.global_next) << 1));
    stream_read(v.globals, u32(s32(v.global_count) * 0x1c));
    stream_read(v.global_strings, 0x100);
}

// @gow1 0001cb88  the LevelData variables read back (all 0x500 cleared first)
void level_vars_load() {
    ScriptVariables& v = g_script_variables;
    for (LevelVar& l : v.levels) {
        l.value = 0;
        l.name_type = 0;
    }
    stream_read(&v.level_next, 4);
    stream_read(v.levels, u32(s32(v.level_next) << 3));
}

// @gow1 0001caf8  the screen fade read back
void fade_load() {
    ScriptVariables& v = g_script_variables;
    for (auto& c : v.fade_rgb) stream_read(&c, 4);
    stream_read(&v.fade_frame, 4);
    stream_read(&v.fade_frames, 4);
    be<u32> mode;
    stream_read(&mode, 4);
    v.fade_mode = u32(mode);
}
}  // namespace

// @gow1 0001cd10  the script variables read back
void script_vars_load() {
    global_vars_load();
    level_vars_load();
    fade_load();
}

// @gow1 0001b69c  a level's handlers told it goes (message 7) and their instances' state kept (once each,
// those in save mode 1, which become mode 2); the record's saved timers replaced by the handlers' timers
void level_handlers_save(VisitedRecord* r) {
    engine::Instance* last = nullptr;
    for (s32 i = 0; i < s32(u16(r->handler_count)); ++i) {
        LevelScriptObj* o = r->handlers.get()[i].get();
        if (!o) continue;
        o->vt->message(o, nullptr, 7);
        engine::Instance* in = o->instance.get();
        if (!in || in == last) continue;
        last = in;
        if (instance_save_mode(in) == 1) {
            instance_set_save_mode(in, 2);
            instance_state_save(r, in);
        }
    }
    object_list_destroy(&r->lists[3]);   // (inlined on the PS3)
    ListHead& timers = g_script_variables.timers;
    for (ListHead* n = timers.next.get(); n != &timers; n = n->next.get()) {
        auto* t = reinterpret_cast<ScriptTimer*>(n);
        auto* o = reinterpret_cast<LevelScriptObj*>(t->obj.get());
        if (addr_of(g_visited_records) + 0x6c * s32(s16(o->record)) != addr_of(r)) continue;
        const u16 id = o->id;
        SavedTimer* s;
        if (ScriptEntity* e = t->entity.get()) {
            u16 node = 0xffff;
            if (engine::Instance* ein = e->instance.get())
                node = reinterpret_cast<const engine::InstanceDef*>(ein->def.get())->node_id;
            s = saved_timer_alloc(sizeof(SavedTimer));
            saved_timer_construct(s, t->time, id, e->id, node);
        } else {
            s = saved_timer_alloc(sizeof(SavedTimer));
            saved_timer_construct(s, t->time, id, 0xffff, 0xffff);
        }
        push_back(r->lists[3], s);
    }
}

// @gow1 0001c994  a handler dropped (message 6): its pending-object node and its timers go
void script_handler_forget(LevelScriptObj* o) {
    ScriptEntityLists& l = g_script_entity_lists;
    o->vt->message(o, nullptr, 6);
    for (ListHead* n = l.list_5394f8.next.get(); n != &l.list_5394f8; n = n->next.get()) {
        auto* p = reinterpret_cast<PendingObj*>(n);
        if (addr_of(p->obj.get()) != addr_of(o)) continue;
        unlink(n);
        mem::pool_free(l.pools[13].get(), p);
        break;
    }
    ListHead& timers = g_script_variables.timers;
    for (ListHead* n = timers.next.get(); n != &timers;) {
        auto* t = reinterpret_cast<ScriptTimer*>(n);
        n = n->next.get();
        if (addr_of(t->obj.get()) != addr_of(o)) continue;
        if (ScriptEntity* e = t->entity.get()) e->timer_refs = s32(e->timer_refs) - 1;
        unlink(&t->link);
        mem::pool_free(l.pools[12].get(), t);
    }
}

}  // namespace gowc::game
