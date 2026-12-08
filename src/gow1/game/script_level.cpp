// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Entities, the level script spawner (0x27d1c) and
// the pieces it uses: the script records of a level are made into script entities (the default type: a
// point on the instance with an id) and level script objects (the other types, script_handlers.cpp) which
// go into the level's visited record; what the record kept of them while the level was away comes back.
#include <cstring>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_handlers.h"
#include "gow1/render/video.h"

namespace gowc::foe {
void instance_state_restore(game::VisitedRecord* r, engine::Instance* in);   // 0x1e304 instance_restore.cpp (message 0x78)
}

// not decompiled yet
extern "C" {
extern gowc::be<gowc::s32> g_00504fe0;   // the default record type (game_systems.cpp handler_add)
}

namespace gowc::game {

// @gow1 0001c434  the player's instance flag 8 set (cleared again after this frame stamp); the followed
// entity jumped
void script_player_jumped() {
    ScriptEntityLists& l = g_script_entity_lists;
    engine::instance_set_flags(static_cast<engine::Instance*>(l.player.get()), 8);
    l.skip_follow = 1;
    l.player_flag8_until = u32(s32(render::g_video.frame));
}

VisitedRecord* visited_record_of(engine::ObjClass* level);   // behaviours.cpp 0xdbec0
void record_handler_set(VisitedRecord* r, LevelScriptObj* h, u16 count);    // 0xdc084
void record_handler_clear(VisitedRecord* r, LevelScriptObj* h);             // 0xdc168

namespace {

engine::ObjClass* level_of(engine::Instance* in) {
    engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
    return static_cast<engine::ObjClass*>(c1->vt->slot_50(c1, in));
}
engine::ObjClass* world_level_of(engine::ObjClass* level) {
    return reinterpret_cast<engine::NodeLevel*>(level)->parent.get();
}

// A script record of a level definition (little-endian in the file; swapped in place by records_swap).
struct ScriptRecord {
    be<f32> xform[16];       // 0x00
    be<u16> joint;           // 0x40
    be<u16> magic;           // 0x42 0x2a once swapped
    be<u16> size;            // 0x44 to the next record
    be<u16> type;            // 0x46 ScriptVariables::handlers index
    be<u16> id;              // 0x48
    be<u16> _4a;             // 0x4a
    be<u16> _4c;             // 0x4c
    be<u16> param_count;     // 0x4e (index, code offset) pairs at 0x54
    be<u16> link_count;      // 0x50 halfwords after the pairs
    be<u16> name_at;         // 0x52 the name's offset in the code block
    be<u16> pairs[2];        // 0x54 then the links, the code block (2-byte header), the name
};
GOWC_OFFSET(ScriptRecord, magic, 0x42);
GOWC_OFFSET(ScriptRecord, pairs, 0x54);

u32 swap32(u32 v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v & 0xff00) << 8) | (v << 24); }
u16 swap16(u16 v) { return u16((v >> 8) | (v << 8)); }
void swap_word(void* p) {
    u32 v;
    std::memcpy(&v, p, 4);
    v = swap32(v);
    std::memcpy(p, &v, 4);
}
void swap_half(void* p) {
    u16 v;
    std::memcpy(&v, p, 2);
    v = swap16(v);
    std::memcpy(p, &v, 2);
}

}  // namespace

// @gow1 0001c5ac  the records from `at` to `end` swapped to the PS3's byte order, up to the first already
// swapped one (its magic reads 0x2a): the matrix words, the header halfwords and, by type, the halfwords
// after it (an entity: only its one pair)
void script_records_swap(u32 at, u32 end) {
    while (at < end) {
        auto* r = ptr<ScriptRecord>(at);
        if (u16(r->magic) == 0x2a) return;
        u8* b = reinterpret_cast<u8*>(r);
        for (u32 i = 0; i < 16; ++i) swap_word(b + 4 * i);
        for (u32 o = 0x40; o <= 0x52; o += 2) swap_half(b + o);
        const u32 n = u16(r->param_count);
        if (s32(u32(u16(r->type))) == s32(g_00504fe0)) {
            if (n == 1) {
                swap_half(b + 0x54);
                swap_half(b + 0x56);
            }
        } else {
            for (u32 i = 0; i < 2 * n; ++i) swap_half(b + 0x54 + 2 * i);
            for (u32 i = 0; i < u16(r->link_count); ++i) swap_half(b + 0x54 + 4 * n + 2 * i);
        }
        at += u16(r->size);
    }
}

// @gow1 0001acfc @gow2-open 0001a120  an instance level's script group (the one keyed by its definition) gets the level as its
// owner and the level its group callback, when the group has no owner yet
void script_group_claim(engine::ObjClass* level) {
    auto* il = reinterpret_cast<engine::InstanceLevel*>(level);
    ListHead* groups = level_script_groups(world_level_of(level));
    if (!groups) return;
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (u32(g->key) != u32(il->_98)) continue;
        if (!g->owner) {
            g->owner = reinterpret_cast<ScriptGroupOwner*>(level);
            engine::instance_level_set_callback(il, bfn<void(engine::InstanceLevel*, void*, u32)>::to_addr(script_group_level_message),
                                                addr_of(g));
        }
        return;
    }
}

// @gow1 00018a10  the entity with this id whose instance's definition has this node id, in any group list
ScriptEntity* script_entity_find(u16 id, u16 node_id) {
    for (s32 i = 0;; ++i) {
        ListHead* groups = script_group_list(i);
        if (!groups) return nullptr;
        for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
            auto* g = reinterpret_cast<ScriptGroup*>(n);
            for (ListHead* m = g->entities.next.get(); m != &g->entities; m = m->next.get()) {
                auto* e = reinterpret_cast<ScriptEntity*>(m);
                if (u16(e->id) != id || !e->instance) continue;
                if (reinterpret_cast<const engine::InstanceDef*>(e->instance->def.get())->node_id == node_id) return e;
            }
        }
    }
}

// @gow1 00019a6c  a timed call: obj->run(e) once the script time reaches `time` (sorted in, after the
// calls of the same time); the entity counts it
void script_timer_add(f32 time, void* obj, ScriptEntity* e) {
    if (e) e->timer_refs = s32(e->timer_refs) + 1;
    auto* t = static_cast<ScriptTimer*>(mem::pool_alloc(g_script_entity_lists.pools[12].get()));
    t->link.next = nullptr;
    t->link.prev = nullptr;
    t->obj = static_cast<ScriptObj*>(obj);
    t->entity = e;
    t->time = time;
    ListHead& timers = g_script_variables.timers;
    ListHead* at = &timers;
    for (ListHead* n = timers.next.get(); n != &timers; n = n->next.get()) {
        if (double(time) < double(f32(reinterpret_cast<ScriptTimer*>(n)->time))) {
            at = n;
            break;
        }
    }
    ListHead* prev = at->prev.get();
    t->link.next = at;
    at->prev = &t->link;
    t->link.prev = prev;
    prev->next = &t->link;
}

// saved_for / saved_drop and handler_state_restore 0x18868: moved to src/engine/game/script_params.cpp (shared with
// GOW2)

// @gow1 00019b80 @gow2-open 00019324  the handler's kept timer (list 3) started again, on the entity it named if that is back
void handler_timer_restore(VisitedRecord* r, LevelScriptObj* h) {
    auto* s = static_cast<SavedTimer*>(saved_for(r->lists[3], h));
    if (!s) return;
    ScriptEntity* e = nullptr;
    if (s16(u16(s->entity_id)) != -1 && s16(u16(s->node_id)) != -1) e = script_entity_find(s->entity_id, s->node_id);
    script_timer_add(s->time, h, e);
    saved_drop(s);
}

// @gow1 00021060 @gow2-open 00022a48  SCR_Entities' instance callback: message 0x78 hands the instance to its level record
// (0x1e304) and drops the callback
void scr_entities_instance_message(engine::Instance* in, u32 msg, u32) {
    if (*ptr<be<u16>>(msg) != 0x78) return;
    engine::ObjClass* level = level_of(in);
    foe::instance_state_restore(visited_record_of(world_level_of(level)), in);
    engine::instance_set_callback(in, nullptr, 0);
}

// @gow1 00021108  SCR_Entities' release: its handlers (type_state: count << 16 | first id) forgotten, taken
// out of the record and destroyed
void scr_entities_release(engine::C4Obj* o) {
    engine::ObjClass* level = level_of(o->owner.get());
    if (VisitedRecord* r = visited_record_of(world_level_of(level))) {
        const u32 st = addr_of(o->type_state.get());
        u32 n = st >> 16;
        u32 i = u32(s32(s16(u16(st))));
        for (; n != 0; n = (n - 1) & 0xffff, ++i) {
            LevelScriptObj* h = r->handlers.get()[i].get();
            if (!h) continue;
            script_handler_forget(h);
            record_handler_clear(r, h);
            h->vt->destroy(h);
        }
    }
    o->type_state = nullptr;
}

// @gow1 00021234  SCR_Entities' enter callback: an active instance whose world level is not going is noted
// on gone_levels (once: the callback is dropped)
void scr_entities_enter(engine::C4Obj* o) {
    engine::Instance* in = o->owner.get();
    static const bool evlog = std::getenv("GOWC_EVLOG") != nullptr;   // port debug aid
    if (evlog) std::fprintf(stderr, "screnter obj %08x active %u\n", addr_of(o), u32(u16(in->state)) & engine::kObjStateActive);
    if (!(u16(in->state) & engine::kObjStateActive)) return;
    engine::ObjClass* world = world_level_of(level_of(in));
    const u16 flags = world->hdr.state;
    if (!(flags & engine::kObjStateDestroy)) {
        ScriptEntityLists& l = g_script_entity_lists;
        auto* v = static_cast<ValueNode*>(mem::pool_alloc(l.pool_c8.get()));
        v->value = in;
        ListHead* last = l.gone_levels.prev.get();
        v->link.next = &l.gone_levels;
        v->link.prev = last;
        l.gone_levels.prev = &v->link;
        last->next = &v->link;
    }
    o->enter = nullptr;
}

// @gow1 00027d1c  SCR_Entities (a class-4 object's run, once): the level's script records (its data) into
// script entities and level script objects. An entity record with one parameter takes its id from that
// expression. A handler gets the record's place, ids and parameters, goes into the record of the level
// (its handlers sized by the frame's "EntityCount"), hears message 0 and gets back what the record kept.
// With handlers made the object keeps their count and first id and gets its release/enter callbacks;
// the instance gets the 0x78 callback. Then the object is killed.
void scr_entities_run(engine::C4Obj* o) {
    static const bool evlog = std::getenv("GOWC_EVLOG") != nullptr;   // port debug aid
    if (evlog) std::fprintf(stderr, "scrrun obj %08x\n", addr_of(o));
    ScriptVariables& v = g_script_variables;
    ScriptEntityLists& l = g_script_entity_lists;
    engine::Instance* in = o->owner.get();
    engine::ObjClass* level = level_of(in);
    engine::ObjClass* world = world_level_of(level);
    u32 found;
    const s32 entity_count = engine::find_named_s("EntityCount", &found);
    l.current = nullptr;
    VisitedRecord* r = visited_record_of(world);
    u32 at = addr_of(o->data.get()) + u32(o->data_offset);
    o->type_state = nullptr;
    const u32 end = at + u32(o->data_size);
    script_records_swap(at, end);
    if (at >= end) {
        v.eval_obj = nullptr;
    } else {
        u32 made = 0;
        s16 first = -1;
        while (at < end) {
            auto* rec = ptr<ScriptRecord>(at);
            engine::Mat4 xform;
            std::memcpy(&xform, rec->xform, sizeof(xform));
            const u32 n = u16(rec->param_count);
            const u32 links = at + 0x54 + 4 * n;
            const u32 block = links + 2 * u16(rec->link_count);
            if (s32(u32(u16(rec->type))) == s32(g_00504fe0)) {
                u16 id = 0;
                if (n == 1) {
                    be<u32> code = 0;
                    const u32 off = u16(rec->pairs[1]);
                    engine::script_code_set(&code, block);
                    v.eval_obj = nullptr;
                    id = u16(engine::script_eval(&code, off + u32(code), engine::kScriptInt));
                }
                script_group_claim(level);
                auto* e = script_entity_alloc();
                engine::Vec4 p;
                p.x = f32(rec->xform[12]);
                p.y = f32(rec->xform[13]);
                p.z = f32(rec->xform[14]);
                p.w = f32(rec->xform[15]);
                script_entity_construct(e, in, p, rec->joint, id, nullptr);
                script_entity_add(e);
            } else {
                const u32 name = block + u16(rec->name_at);
                LevelScriptObj* h = v.handlers[u16(rec->type)].get()();
                h->id = rec->id;
                h->name = ptr<const char>(name);
                h->record = r == &g_visited_records[0] ? 0 : r == &g_visited_records[1] ? 1 : -1;
                std::memcpy(h->xform, &xform, sizeof(xform));
                h->joint = rec->joint;
                h->instance = in;
                h->rec_4a = rec->_4a;
                h->rec_4c = rec->_4c;
                engine::script_code_set(&h->code, block);
                h->link_count = rec->link_count;
                if (u16(rec->link_count) != 0) h->links = ptr<be<u16>>(links);
                v.eval_obj = reinterpret_cast<ScriptObj*>(h);
                h->vt->init(h, rec->pairs, n);
                record_handler_set(r, h, u16(entity_count));
                if (first < 0) first = s16(u16(h->id));
                ++made;
                l.handler_strings = name + u32(std::strlen(ptr<const char>(name))) + 1;
                h->vt->message(h, nullptr, 0);
                handler_state_restore(r, h);
                handler_timer_restore(r, h);
            }
            at += u16(rec->size);
        }
        v.eval_obj = nullptr;
        if ((made & 0xffff) != 0) {
            o->type_state = ptr<void>(((made & 0xffff) << 16) | u32(s32(first)));
            o->enter = reinterpret_cast<void*>(scr_entities_enter);
            o->release = scr_entities_release;
            engine::instance_set_callback(in, scr_entities_instance_message, 0);
        }
    }
    o->delay = -1;
    o->run = nullptr;
    o->state = u16(o->state) | engine::kObjStateKill;
}

}  // namespace gowc::game

