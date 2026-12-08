// SuperMedo God of War Collection PC - decompiled GOW1: small script entity helpers:
// an entity let go when its instance goes (0x201d4 / 0x20068), the id of an instance's entity (0x20bf0) and a
// handler's position (0x27cc8).
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_entities.h"

namespace gowc::game {

engine::Mat4* handler_place(engine::Mat4* out, LevelScriptObj* o);   // 0x2779c script_start.cpp

// @gow1 00020068 @gow2-open 0002045c  the script entity of `in` let go: in the script groups of the world level its instance level
// was made in, the group of that instance level; its entity for `in` (if any) unlinked, the instance given the
// script callback back (argument 0), the entity released and freed. Only the first group of the level is
// searched.
void script_instance_drop(engine::Instance* in) {
    engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
    auto* level = static_cast<engine::ObjClass*>(c1->vt->slot_50(c1, in));
    ListHead* groups = level_script_groups(reinterpret_cast<engine::NodeLevel*>(level)->parent.get());
    if (!groups) return;
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (!g->owner || addr_of(g->owner.get()) != addr_of(level)) continue;
        ListHead* list = &g->entities;
        for (ListHead* m = list->next.get(); m != list; m = m->next.get()) {
            auto* e = reinterpret_cast<ScriptEntity*>(m);
            if (e->instance.get() != in) continue;
            engine::instance_set_callback(in, script_instance_callback, 0);
            ListHead* prev = e->link.prev.get();
            prev->next = e->link.next.get();
            ListHead* next = e->link.next.get();
            e->link.next = nullptr;
            next->prev = prev;
            e->link.prev = nullptr;
            script_entity_release(e);
            script_entity_free(e);
            return;
        }
        return;
    }
}

// @gow1 000201d4 @gow2-open 000205c8  an entity's instance (if any) let go
void script_entity_drop(ScriptEntity* e) {
    if (e->instance) script_instance_drop(e->instance.get());
}

// @gow1 00020bf0  the id of an instance's script entity (0xffff: it has none)
u16 script_entity_id_of(void* instance) {
    ScriptEntity* e = script_entity_of(instance);
    return e ? u16(e->id) : u16(0xffff);
}

// @gow1 00027cc8 @gow2-open 0002c0bc  a handler's position (its place's translation row)
engine::Vec4* handler_pos(engine::Vec4* out, LevelScriptObj* o) {
    engine::Mat4 m;
    handler_place(&m, o);
    out->x = f32(m.m[12]);
    out->y = f32(m.m[13]);
    out->z = f32(m.m[14]);
    out->w = f32(m.m[15]);
    return out;
}

}  // namespace gowc::game
