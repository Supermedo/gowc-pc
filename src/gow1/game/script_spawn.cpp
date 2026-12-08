// SuperMedo God of War Collection PC - decompiled GOW1: instances the scripts make and know. A spawn takes an
// instance definition by name hash out of the level caches, places it, gives it its HFSM behaviours and a
// script entity (a point on one of its joints the triggers follow) and activates it. The hero ("goHero",
// behaviour "Player") is made this way once its wad has loaded.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/core/behavior_types.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/material_pages.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/saved_level_obj.h"
#include "gow1/core/quat.h"
#include "gow1/vfs/tweak_template.h"
#include "sdk/libc.h"

// not decompiled yet
namespace gowc::game { void script_entity_drop(gowc::game::ScriptEntity* e); }   // 0x201d4 (B)
extern "C" {
extern gowc::bep<void> g_0053a6b4;                    // the object handle table (level_loader.cpp)
extern gowc::be<gowc::f32> g_0052b750;                // the frame step
}

namespace gowc::engine {
struct Chest;
const u8* chest_state(Chest* c);   // 0x6bd00 chest.cpp
}  // namespace gowc::engine

extern gowc::bep<gowc::vfs::TweakTemplate> g_00535134;   // the AI1 template (game_templates.cpp)

namespace gowc::game {

void instance_saved_children_release(engine::Instance* in);   // 0x18f58
s32 anim_player_clip(engine::Obj* anim);                      // 0x18d6c script_frame.cpp

using engine::Instance;
using engine::ObjClass;
using engine::ObjHdr;

namespace {

ObjClass* obj_class_at(u32 i) { return g_006cffd0[i].get(); }
ObjClass* class_of(ObjHdr* o) { return engine::obj_class_of(o); }

void entity_clear_tables(ScriptEntity* e) {
    for (int i = 0; i < 12; ++i) {
        e->_30[i] = 0;
        e->_78[i] = 0;
        e->_60[i] = 0xffff;
    }
}

// the instance level an instance belongs to (class 1's slot 0x50)
ObjClass* level_of(Instance* in) {
    ObjClass* c1 = obj_class_at(engine::kClassInstance);
    return static_cast<ObjClass*>(c1->vt->slot_50(c1, in));
}

// the world level an instance level was made in
ObjClass* world_level_of(ObjClass* level) { return reinterpret_cast<engine::NodeLevel*>(level)->parent.get(); }

}  // namespace

// script_entity_construct (0x15648 / 0x1b5fc) moved to src/engine/game/script_entity_shared.cpp (// GOW2 shares it; declared in script_entities.h)

// @gow1 000156e8 @gow1 0001b574  an entity at an instance's origin with no id; frozen (no trigger checks)
void script_entity_construct_frozen(ScriptEntity* e, Instance* in, void* level) {
    e->link.next = nullptr;
    e->link.prev = nullptr;
    e->instance = in;
    e->offset[0] = 0.0f;
    e->offset[3] = 1.0f;
    e->offset[2] = 0.0f;
    e->offset[1] = 0.0f;
    e->timer_refs = 0;
    e->level = level;
    e->flags = kEntityFrozen;
    e->joint = 0;
    e->id = 0;
    e->obj = nullptr;
    entity_clear_tables(e);
}

// script_group_construct (0x15a2c / 0x1b298) moved to src/engine/game/script_entity_shared.cpp

// @gow1 00019ea0
ScriptGroup* script_group_alloc() {
    return static_cast<ScriptGroup*>(mem::pool_alloc(g_script_entity_lists.pools[1].get()));
}

// @gow1 00019ed0
ScriptEntity* script_entity_alloc() {
    return static_cast<ScriptEntity*>(mem::pool_alloc(g_script_entity_lists.pools[2].get()));
}

// @gow1 000201e8  (GOW2 twin 0x205dc: script_instance_callback2) a script entity's instance callback: events 0x79 / 0x7a are ignored; 0x7b (the instance
// goes) drops the callback, tells its class 4 children and lets the entity go. An entity whose instance is
// already gone hears nothing.
void script_instance_callback(Instance* in, u32 event, u32 arg) {
    auto* e = ptr<ScriptEntity>(arg);
    if (e && !e->instance) return;
    const u32 type = *ptr<be<u16>>(event);
    if (type != 0x7b) return;   // (the PS3 tests 0x79 and 0x7a first)
    engine::instance_set_callback(in, nullptr, 0);
    instance_saved_children_release(in);
    if (e) gowc::game::script_entity_drop(e);
}

// @gow1 000202a0  the entity of an instance (null: it has none): in the group of its level, among the groups
// of the world level that level was made in
ScriptEntity* script_entity_of(void* instance) {
    if (!instance) return nullptr;
    ObjClass* level = level_of(static_cast<Instance*>(instance));
    ListHead* groups = level_script_groups(world_level_of(level));
    if (!groups) return nullptr;
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (addr_of(g->owner.get()) != addr_of(level)) continue;
        for (ListHead* m = g->entities.next.get(); m != &g->entities; m = m->next.get()) {
            auto* e = reinterpret_cast<ScriptEntity*>(m);
            if (e->instance.get() == instance) return e;
        }
        return nullptr;
    }
    return nullptr;
}

// @gow1 00020c2c  the entity at the end of its level's group; the first entity of a level makes the group
// (at the end of the world level's groups) and gives the level the group callback
void script_entity_add(ScriptEntity* e) {
    ObjClass* level = level_of(e->instance.get());
    auto* il = reinterpret_cast<engine::InstanceLevel*>(level);
    ListHead* groups = level_script_groups(world_level_of(level));
    auto add_to = [e](ScriptGroup* g) {
        ListHead* last = g->entities.prev.get();
        e->link.next = &g->entities;
        g->entities.prev = &e->link;
        e->link.prev = last;
        last->next = &e->link;
    };
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (u32(g->key) != u32(il->_98)) continue;
        if (!g->owner) g->owner = reinterpret_cast<ScriptGroupOwner*>(level);
        add_to(g);
        return;
    }
    ScriptGroup* g = script_group_alloc();
    script_group_construct(g, level);
    add_to(g);
    ListHead* last = groups->prev.get();
    groups->prev = &g->link;
    g->link.prev = last;
    g->link.next = groups;
    last->next = &g->link;
    engine::instance_level_set_callback(il, bfn<void(engine::InstanceLevel*, void*, u32)>::to_addr(script_group_level_message),
                                        addr_of(g));
}

// ---- a group's level going away and coming back: its entities' instances are put away as saved objects
// (e->obj) and made again from them

// @gow1 000158b8  the entity ends this frame (1) or is removed on the next (0)
void script_entity_end(ScriptEntity* e, u32 ending) {
    if (ending) {
        e->flags = u32(e->flags) | kEntityEnding;
        return;
    }
    e->flags = u32(e->flags) | kEntityDead;
}

// @gow1 00015a08 @gow2-twin 00014e00  1: the game made the entity (no level); else it forgets its level and gives 0
u32 script_entity_unclaim(ScriptEntity* e) {
    if (!e->level) return 1;
    e->level = nullptr;
    return 0;
}

// @gow1 00019878  the entity back with its group's level (world: the world level it is in): a saved entity's
// instance made again (in the level its object names; the object then freed; no id: frozen), else its
// instance (when it has one and no level) gets the script callback again
void script_entity_return(ScriptEntity* e, void* world) {
    auto* saved = reinterpret_cast<SavedObj*>(e->obj.get());
    if (!saved) {
        if (e->instance && !e->level) engine::instance_set_callback(e->instance.get(), script_instance_callback, addr_of(e));
        return;
    }
    void* level = e->level.get();
    if (!level) {
        level = saved->vt->level_find(saved, world);
        e->level = level;
        saved = reinterpret_cast<SavedObj*>(e->obj.get());
    }
    Instance* in = saved->vt->respawn(saved, level, &e->joint, &e->id);
    e->instance = in;
    if (in) {
        engine::instance_set_callback(in, script_instance_callback, addr_of(e));
        if (auto* o = reinterpret_cast<SavedObj*>(e->obj.get())) o->vt->destroy(o);
        e->obj = nullptr;
    }
    if (u16(e->id) == 0) e->flags = kEntityFrozen;
}

// @gow1 000199ec @gow2-open 0001916c  the group's level is active again: each entity back, the group active
void script_group_activate(ScriptGroup* g) {
    void* world = reinterpret_cast<engine::NodeLevel*>(g->owner.get())->parent.get();
    for (ListHead* n = g->entities.next.get(); n != &g->entities; n = n->next.get())
        script_entity_return(reinterpret_cast<ScriptEntity*>(n), world);
    g->active = 1;
}

// @gow1 000253ec @gow2-open 0002927c  an entity's instance put away: its saved object made, the instance's callback dropped, its
// class 4 children told and its definition handed back
SavedObj* script_entity_save(void* level, ScriptEntity* e) {
    auto* saved = reinterpret_cast<SavedObj*>(script_entity_saved_obj(level, e));
    Instance* in = e->instance.get();
    engine::instance_set_callback(in, nullptr, 0);
    instance_saved_children_release(in);
    engine::instance_def_release(in);
    return saved;
}

// @gow1 0002545c @gow2-open 000292ec  an entity of a level that goes inactive: one with a level and an instance keeps a saved
// object instead of the instance (none made: it ends)
void script_entity_put_away(ScriptEntity* e) {
    if (!e->level || !e->instance) return;
    SavedObj* saved = script_entity_save(e->level.get(), e);
    e->obj = reinterpret_cast<ScriptObj*>(saved);
    e->instance = nullptr;
    if (!saved) script_entity_end(e, 1);
}

// @gow1 000254e8 @gow2-open 00029378  the group's level is inactive: each entity put away, the group inactive
void script_group_deactivate(ScriptGroup* g) {
    for (ListHead* n = g->entities.next.get(); n != &g->entities; n = n->next.get())
        script_entity_put_away(reinterpret_cast<ScriptEntity*>(n));
    g->active = 0;
}

// @gow1 00019794 @gow2-open 00018f14  the group's level is gone: the entities the game made are dropped (their callbacks off,
// released and freed); the others forget the level; the group has no owner
void script_group_level_gone(ScriptGroup* g) {
    ListHead* head = &g->entities;
    for (ListHead* n = head->next.get(); n != head;) {
        ListHead* next = n->next.get();
        auto* e = reinterpret_cast<ScriptEntity*>(n);
        if (script_entity_unclaim(e)) {
            if (e->instance) engine::instance_set_callback(e->instance.get(), nullptr, 0);
            ListHead* prev = n->prev.get();
            prev->next = n->next;
            ListHead* after = n->next.get();
            n->next = nullptr;
            after->prev = prev;
            n->prev = nullptr;
            script_entity_release(e);
            script_entity_free(e);
        }
        n = next;
    }
    g->owner = nullptr;
}

// @gow1 00025550  a script group's level callback: 0x79 the level active, 0x7a inactive, 0x7b gone (the
// callback dropped)
void script_group_level_message(engine::InstanceLevel* l, void* msg, u32 group) {
    auto* g = ptr<ScriptGroup>(group);
    if (!g) return;
    switch (*static_cast<const be<u16>*>(msg)) {
    case 0x79:
        script_group_activate(g);
        return;
    case 0x7a:
        script_group_deactivate(g);
        return;
    case 0x7b:
        engine::instance_level_set_callback(l, 0, 0);
        script_group_level_gone(g);
        return;
    default:
        return;
    }
}

// @gow1 0001adb0  an instance level's script group (keyed by its _98) gets its level back: the level is the
// group's owner, or found again among the current instance levels of the same world level; the level gets
// the group callback, and an inactive group is made active
void script_group_reclaim(engine::InstanceLevel* level) {
    ListHead* groups = level_script_groups(level->parent.get());
    if (!groups) return;
    ScriptGroup* g = nullptr;
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        if (u32(reinterpret_cast<ScriptGroup*>(n)->key) == u32(level->_98)) {
            g = reinterpret_cast<ScriptGroup*>(n);
            break;
        }
    }
    if (!g) return;
    if (!g->owner) {
        auto* cur = reinterpret_cast<engine::LevelClass*>(engine::base_level(obj_class_at(engine::kClassInstance)));
        engine::InstanceLevel* found = engine::instance_level_find(cur, level->parent.get(), u32(level->_98));
        g->owner = reinterpret_cast<ScriptGroupOwner*>(found);
        if (!found) return;
    }
    engine::instance_level_set_callback(reinterpret_cast<engine::InstanceLevel*>(g->owner.get()),
                                        bfn<void(engine::InstanceLevel*, void*, u32)>::to_addr(script_group_level_message),
                                        addr_of(g));
    if (g->owner && !u32(g->active)) script_group_activate(g);
}

// SpawnBehaviour: game/saved_level_obj.h

namespace {

// a def for one behaviour, from pools[0] with the data copied after it (+0x10)
engine::HfsmDef* spawn_behaviour_def(const SpawnBehaviour& b) {
    const u32 size = behavior::data_size(s8(behavior::find(b.name.get())));
    auto* d = static_cast<engine::HfsmDef*>(mem::pool_alloc(g_script_entity_lists.pools[0].get()));
    u8* data = nullptr;
    if (size != 0) {
        data = reinterpret_cast<u8*>(d) + 0x10;
        std::memcpy(data, b.data.get(), size);
    }
    engine::hfsm_def_init(d, b.name.get(), nullptr, 0);
    d->data = data;
    return d;
}

}  // namespace

// @gow1 00021920  an instance of the definition `hash` names, from the level caches, placed at xform and
// activated, with the behaviours given (its HFSMs get the new defs and restart; more are made). With an
// id it gets a script entity on the root joint (its model's, or its first class 15 child's) whose triggers
// are reported at once; otherwise only when make_entity asks, a frozen one. Without no_level the spawner's
// instance level (and its world level) are entered around the spawn and the spawner is noted as the
// entity's level.
Instance* script_spawn(void* spawner, const engine::Mat4* xform, u32 hash, s32 no_level, u32 id, s32 make_entity,
                       s32 behaviour_count, const SpawnBehaviour* behaviours) {
    ScriptEntityLists& l = g_script_entity_lists;
    ObjClass* level = nullptr;
    if (!no_level) {
        const u32 inst = u32(*reinterpret_cast<be<u32>*>(static_cast<u8*>(spawner) + 0x58));
        if (inst) level = level_of(ptr<Instance>(inst));
        l._f8 = 1;
        ObjClass* wl = world_level_of(level);
        ObjClass* wc = class_of(&wl->hdr);
        wc->vt->slot_40(wc, &wl->hdr);
    } else {
        l._f8 = 1;
    }
    auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(hash));
    Instance* in = nullptr;
    if (def) {
        if (!no_level) {
            ObjClass* lc = class_of(&level->hdr);
            lc->vt->slot_40(lc, &level->hdr);
        }
        in = engine::instance_from_def(def);
        if (in) {
            if (u16(in->state) & engine::kObjStateActive) {
                ObjClass* c = class_of(in);
                c->vt->deactivate(c, in);
            }
            in->local = *xform;
            const u64 stamp = u64(engine::g_xform_stamp) + 1;
            engine::g_xform_stamp = stamp;
            in->_f8 = 0;
            in->stamp = s16(in->joint) == engine::kJointNone ? stamp : 0;
            auto* c1 = reinterpret_cast<engine::InstanceSet*>(obj_class_at(engine::kClassInstance));
            c1->_d8 = addr_of(in);
            u32 link = addr_of(in->children[engine::child_slot(engine::kClassList23)].get());
            s32 i = 0;
            // the HFSMs it already has take the first behaviours
            while (i < behaviour_count && link) {
                auto* h = reinterpret_cast<engine::Hfsm*>(link == 0x14 ? nullptr : ptr<u8>(link - 0x18));
                engine::HfsmDef* d = spawn_behaviour_def(behaviours[i++]);
                h->obj.def = reinterpret_cast<engine::ObjDef*>(d);
                h->vt->reset(h, 1);
                if (i == behaviour_count) break;
                link = u32(*ptr<be<u32>>(link));
            }
            // the others get new HFSMs
            for (; i < behaviour_count;) {
                engine::HfsmDef* d = spawn_behaviour_def(behaviours[i++]);
                ObjClass* hc = obj_class_at(engine::obj_class(u32(d->id)));
                ObjHdr* o = hc->vt->create(hc, reinterpret_cast<engine::ObjDef*>(d));
                engine::Hfsm* h = engine::hfsm_of(o);
                engine::instance_add_child(in, h ? &h->obj : nullptr);
            }
            c1->_d8 = 0;
        }
        if (!no_level) {
            ObjClass* c1 = obj_class_at(engine::kClassInstance);
            c1->vt->slot_44(c1);
        }
    }
    if (in) {
        ScriptEntity* e = nullptr;
        void* from = no_level ? nullptr : spawner;
        if (id == 0) {
            if (make_entity) {
                e = script_entity_alloc();
                script_entity_construct_frozen(e, in, from);
                script_entity_add(e);
            }
        } else {
            const u32 link = addr_of(in->children[engine::child_slot(15)].get());
            u16 joint;
            if (link && link != 0x14) {
                const u32 draw = u32(*ptr<be<u32>>(link - 0x14 + 0xe8));
                joint = u16(*ptr<be<u16>>(u32(*ptr<be<u32>>(draw)) + 0x36));
            } else {
                joint = u16(in->model->root_joint);
            }
            e = script_entity_alloc();
            engine::Vec4 origin;
            origin.x = 0.0f;
            origin.y = 0.0f;
            origin.z = 0.0f;
            origin.w = 1.0f;
            script_entity_construct(e, in, origin, joint, u16(id), from);
            script_entity_add(e);
            script_entity_spawn_triggers(e);
        }
        engine::instance_set_callback(in, script_instance_callback, addr_of(e));
        if (no_level) {
            ObjClass* c = class_of(in);
            c->vt->activate(c, in);
            l._f8 = 0;
            return in;
        }
        level->vt->activate(level, in);
    } else if (no_level) {
        l._f8 = 0;
        return nullptr;
    }
    ObjClass* world = obj_class_at(27);
    world->vt->slot_44(world);
    l._f8 = 0;
    return in;
}

// @gow1 000220d8  the hero: once, in the world's default level's "WAD_R_Hero" (entered around it), "goHero"
// with the "Player" behaviour and script entity id 1, placed at the origin; its entity is the one the game
// follows, and starts frozen
void hero_spawn() {
    ScriptEntityLists& l = g_script_entity_lists;
    if (l.player) return;
    engine::Mat4 xform;
    for (int i = 0; i < 16; ++i) xform.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const SpawnBehaviour player[1] = {{"Player", nullptr}};
    auto* world = engine::lset(obj_class_at(27));
    auto* base = reinterpret_cast<engine::LevelClass*>(engine::sub_at(world, u32(world->base_slot)));
    engine::WorldLevel* wl = engine::level_class_find(base, "WAD_R_Hero");
    ObjClass* wc = class_of(&wl->hdr);
    wc->vt->slot_40(wc, &wl->hdr);
    const u32 hash = engine::name_hash("goHero", 0);
    l.player = script_spawn(nullptr, &xform, hash, 1, 1, 0, 1, player);
    ScriptEntity* e = script_entity_of(l.player.get());
    e->flags = u32(e->flags) | kEntityFrozen;
    l.followed = e;
    ObjClass* w = obj_class_at(27);
    w->vt->slot_44(w);
}

// @gow1 00018eb0  a class 23 child's saved record let go (only one that is in use, +9): the child told
// (its slot 0x1c with 0) and the record back to pools[0]
void saved_child_release(u8* child) {
    auto& rec_ref = *reinterpret_cast<be<u32>*>(child + 0x20);
    u8* rec = ptr<u8>(u32(rec_ref));
    if (!rec || rec[9] == 0) return;
    engine::vcall<void>(child, 7, 0u);
    rec_ref = 0;
    *reinterpret_cast<be<u32>*>(rec + 4) = 0;
    mem::pool_free(g_script_entity_lists.pools[0].get(), rec);
}

// @gow1 00018f58  every class 23 child of the instance lets its saved record go (the child object starts 4
// bytes before its ObjHdr, so its sibling link is at +0x18)
void instance_saved_children_release(engine::Instance* in) {
    for (u32 link = addr_of(in->children[engine::child_slot(23)].get()); link; link = u32(*ptr<be<u32>>(link)))
        saved_child_release(link == 0x14 ? nullptr : ptr<u8>(link - 0x18));
}

u32 script_instance_remove(engine::Instance* in);   // 0x20438 below

// @gow1 000207b4  an HFSM (a class 23 child of a script instance, `h`) is used up: an entity the game made
// ends at once (the instance loses the script callback); else the HFSM's saved record is let go and, once no
// class 23 child of the instance keeps one, the instance is removed. Its result (else 0)
u32 hfsm_used_up(engine::Hfsm* h) {
    auto* in = ptr<engine::Instance>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(h) + 0x1c)));
    if (engine::instance_get_callback(in, nullptr) != script_instance_callback) return 0;
    if (ScriptEntity* e = script_entity_of(in); e && !e->level) {
        engine::instance_set_callback(in, nullptr, 0);
        script_entity_end(e, 1);
        return 0;
    }
    saved_child_release(reinterpret_cast<u8*>(h));
    for (u32 link = addr_of(in->children[engine::child_slot(23)].get()); link; link = u32(*ptr<be<u32>>(link))) {
        const u8* child = link == 0x14 ? nullptr : ptr<u8>(link - 0x18);
        if (u32(*reinterpret_cast<const be<u32>*>(child + 0x20)) != 0) return 0;
    }
    return script_instance_remove(in);
}

// @gow1 000203b8  an instance with the script callback is told it died: its entity (if any) ends at once
// (script_entity_end_notify). 1: it had the script callback and an entity
u32 script_instance_died(engine::Instance* in) {
    if (engine::instance_get_callback(in, nullptr) != script_instance_callback) return 0;
    ScriptEntity* e = script_entity_of(in);
    if (!e) return 1;
    script_entity_end_notify(e);
    return 1;
}

// @gow1 00020438  a script instance removed at once (it must still have the script callback, which is
// cleared): without an entity its saved children go, it is deactivated and noted on gone_defs; an entity
// from a level (or the player's) ends this frame and is marked kEntityNoteDef the same way, a game-made one
// is removed next frame. 1: deactivated here.
u32 script_instance_remove(engine::Instance* in) {
    if (engine::instance_get_callback(in, nullptr) != script_instance_callback) return 0;
    engine::instance_set_callback(in, nullptr, 0);
    ScriptEntity* e = script_entity_of(in);
    ScriptEntityLists& l = g_script_entity_lists;
    auto deactivate = [in] {
        instance_saved_children_release(in);
        ObjClass* m = engine::obj_class_of(in);
        m->vt->deactivate(m, in);
    };
    if (!e) {
        deactivate();
        auto* n = static_cast<ValueNode*>(mem::pool_alloc(l.pool_c8.get()));
        n->link.prev = nullptr;
        n->value = in;
        ListHead* last = l.gone_defs.prev.get();
        n->link.next = &l.gone_defs;
        l.gone_defs.prev = &n->link;
        n->link.prev = last;
        last->next = &n->link;
        return 1;
    }
    if (e->level || addr_of(in) == addr_of(l.player.get())) {
        script_entity_end(e, 1);
        deactivate();
        e->flags = u32(e->flags) | kEntityNoteDef;
        return 1;
    }
    script_entity_end(e, 0);
    return 0;
}

// @gow1 000208d4  a script instance ends (it must still have the script callback, whose argument is cleared):
// an entity of its own ends this frame (a game-made one also loses the callback). 1: it had the callback
u32 script_instance_end(engine::Instance* in) {
    auto cb = engine::instance_get_callback(in, nullptr);
    if (cb != script_instance_callback) return 0;
    engine::instance_set_callback(in, cb, 0);
    ScriptEntity* e = script_entity_of(in);
    if (!e) return 1;
    if (!e->level) engine::instance_set_callback(in, nullptr, 0);
    script_entity_end(e, 1);
    return 1;
}

// @gow1 00020f9c  the level script handler that made an instance: its entity's saved object (a game-made
// entity's: a spawn or level object record) asked for it in the instance's world level (0: none). An entity
// from a level gives its level instead (as on the PS3).
LevelScriptObj* script_instance_handler(engine::Instance* in) {
    ScriptEntity* e = script_entity_of(in);
    if (!e) return nullptr;
    if (e->level) return static_cast<LevelScriptObj*>(e->level.get());
    auto* o = reinterpret_cast<SavedObj*>(e->obj.get());
    if (!o) return nullptr;
    ObjClass* c1 = obj_class_at(engine::kClassInstance);
    auto* lv = static_cast<u8*>(c1->vt->slot_50(c1, in));
    return static_cast<LevelScriptObj*>(o->vt->level_find(o, ptr<void>(u32(*reinterpret_cast<be<u32>*>(lv + 0x88)))));
}


void saved_obj_save(SavedObj*);
void saved_obj_load(SavedObj*);

// ---- a script spawn's saved record (an enemy a handler made: made again with the level)

// place_pack (0x2455c) and place_unpack (0x153b0) moved to src/engine/game/place_pack.cpp (// shared with GOW2)
void place_pack(const engine::Mat4* m, be<f32>* x, be<f32>* y, be<f32>* z, be<u16>* scale, s8* qx, s8* qy,
                s8* qz, s8* qw);

namespace {
char g_go_name[0x80] = "go";   // 0x504fe8 "go" + a name
}  // namespace

// @gow1 000192b0  an instance definition's name: "go" put before it unless it starts so
const char* go_name(const char* name) {
    if (name && sdk::strnicmp(name, g_go_name, 2) != 0) {
        std::strcpy(g_go_name + 2, name);
        return g_go_name;
    }
    return name;
}

// @gow1 00360ab4 @gow2-twin 003a70bc @gow2-twin 003a70f8 @gow2-twin 003a7134 @gow2-twin 003a7170 @gow2-twin 003a71ac @gow2-twin 003a71e8 @gow2-twin 003a7224 @gow2-twin 003a7260 @gow2-twin 003a729c @gow2-twin 003a72d8 @gow2-twin 003a7314 @gow1 00360c94 @gow1 00360be0
void saved_spawn_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360ca0  (0x191b0 inlined: back to pools[11])
// @gow1-inline 000191b0
void saved_spawn_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    mem::pool_free(g_script_entity_lists.pools[11].get(), o);
}
// @gow1 00360a24 @gow2-twin 003a6fcc @gow1 00448ee0 @gow2-twin 0048e260
u32 saved_spawn_kind(SavedObj*) { return 3; }
// @gow1 000db844 @gow2-twin 000f4114 @gow2-twin 000f411c @gow2-twin 000f4124 @gow2-twin 000f412c @gow2-twin 000f4134 @gow2-twin 000f413c @gow2-twin 000f4144 @gow1 000db86c
u32 saved_spawn_data_offset(SavedObj*) { return 0xc; }
// @gow1 00360a2c
u32 saved_spawn_data_size(SavedObj*) { return 0x25; }

// @gow1 0001abac  the handler `id` of the world level's visited record
LevelScriptObj* record_handler(u16 id, void* world) {
    VisitedRecord* r = visited_record_of(static_cast<ObjClass*>(world));
    return r->handlers.get()[id].get();
}
// @gow1 0001abfc  the record's spawn handler in the world level
void* saved_spawn_level_find(SavedObj* o, void* world) {
    return record_handler(u16(static_cast<SavedSpawn*>(o)->handler_id), world);
}

// @gow1 00022848  the record's enemy spawned by its handler: the AI1 entry's soldier model ("go" + name) at
// the packed place with behaviour "Enemy1" (the record's parameters from +0x22 its data); its site waypoint
// ("CLI_WYP_Site<n>") forgotten (-1) when the level has none. Asked for the joint / id: the entity's root
// joint (the class 15 child's, else the model's) and the record's id, the instance made with none; else it
// gets the record's id (a frozen entity when that is 0). Null when the model is not loaded.
engine::Instance* saved_spawn_respawn(SavedObj* so, void* spawner, be<u16>* joint, be<u16>* id) {
    auto* s = static_cast<SavedSpawn*>(so);
    auto* ai = reinterpret_cast<u8*>(vfs::template_instance(g_00535134.get(), u16(s16(s->ai1)), true));
    const u8* soldier = *reinterpret_cast<const bep<u8>*>(ai + 0x14);
    const char* model = go_name(reinterpret_cast<const bep<const char>*>(soldier + 8)->get());
    char site[0x40];
    std::snprintf(site, sizeof site, "CLI_WYP_Site%d", s32(s16(s->site)));
    ObjClass* level = level_of(reinterpret_cast<LevelScriptObj*>(spawner)->instance.get());
    u8* owner = *reinterpret_cast<bep<u8>*>(reinterpret_cast<u8*>(level) + 0x88);
    auto* hdr = reinterpret_cast<ObjHdr*>(owner + 4);
    ObjClass* oc = class_of(hdr);
    oc->vt->slot_40(oc, hdr);
    const u32 hash = engine::name_hash(model, 0);
    const void* def = engine::find_hashed(hash);
    void* wyp = engine::find_named(site);
    ObjClass* world = obj_class_at(27);
    world->vt->slot_44(world);
    if (!def) return nullptr;
    if (!wyp) s->site = -1;
    const SpawnBehaviour enemy[1] = {{"Enemy1", reinterpret_cast<const void*>(&s->ai1)}};
    engine::Mat4 xform;
    u32 eid = 0;
    s32 frozen = 0;
    if (!id) {
        eid = u16(s->entity_id);
        frozen = u16(s->entity_id) == 0;
    }
    place_unpack(s->pos[0], s->pos[1], s->pos[2], &xform, s->scale, s->quat[0], s->quat[1], s->quat[2],
                 s->quat[3]);
    Instance* in = script_spawn(spawner, &xform, hash, 0, eid, frozen, 1, enemy);
    if (!in) return nullptr;
    if (joint) {
        const u32 link = addr_of(in->children[engine::child_slot(15)].get());
        if (link && link != 0x14) {
            const u32 draw = u32(*ptr<be<u32>>(link - 0x14 + 0xe8));
            *joint = u16(u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(draw)) + 0x34)));
        } else {
            *joint = u16(in->model->root_joint);
        }
    }
    if (id) *id = u16(s->entity_id);
    return in;
}

const SavedObjVt g_saved_spawn_vt = {   // @gow1 004d2c70
    saved_spawn_dtor, saved_spawn_destroy, saved_spawn_kind, saved_spawn_data_offset, saved_spawn_data_size,
    saved_spawn_level_find, saved_spawn_respawn, saved_obj_save, saved_obj_load, nullptr, nullptr, nullptr,
};

// @gow1 00024a70 @gow1 00025960  a spawn record (not linked) for the handler `handler_id`, the place packed, the entity id
// and the spawn parameters (8 halfwords from +0x22)
void saved_spawn_construct(SavedSpawn* s, u16 handler_id, const engine::Mat4* place, const be<u16>* params,
                           u16 entity_id) {
    s->link.next = nullptr;
    s->link.prev = nullptr;
    s->vt = &g_saved_obj_vt;
    s->handler_id = handler_id;
    s->entity_id = entity_id;
    s->vt = &g_saved_spawn_vt;
    place_pack(place, &s->pos[0], &s->pos[1], &s->pos[2], &s->scale, &s->quat[0], &s->quat[1], &s->quat[2],
               &s->quat[3]);
    std::memcpy(&s->ai1, params, 0x10);
}

// ---- an instance of a level's script handler kept while its level is away (kind 7, pools[10], vtable
// 0x4d2c40): its definition's name, its place, its animation and the state its behaviours keep

// SavedLevelObj: game/saved_level_obj.h

// @gow1 00360af0
void saved_level_obj_dtor(SavedObj* o) { o->vt = &g_saved_obj_vt; }
// @gow1 00360ac0 @gow2-open 003a70c8 @gow2-open 003a7140 @gow2-open 003a717c @gow2-open 003a71b8 @gow2-open 003a71f4 @gow2-open 003a7230 @gow2-open 003a726c @gow2-open 003a72a8 @gow2-open 003a72e4 @gow2-open 003a7320  (0x19180: back to pools[10])
// @gow1-inline 00019180
void saved_level_obj_destroy(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    mem::pool_free(g_script_entity_lists.pools[10].get(), o);
}
// @gow1 00360a34 @gow2-twin 003a701c
u32 saved_level_obj_kind(SavedObj*) { return 7; }
// @gow1 000db84c
u32 saved_level_obj_data_offset(SavedObj*) { return 0xc; }
// @gow1 00360a3c @gow2-twin 003a7024
u32 saved_level_obj_data_size(SavedObj*) { return 0x32; }
// @gow1 0001abf4  the record's handler in the world level
void* saved_level_obj_level_find(SavedObj* o, void* world) {
    return record_handler(u16(static_cast<SavedLevelObj*>(o)->handler_id), world);
}

const SavedObjVt g_saved_level_obj_vt = {   // @gow1 004d2c40
    saved_level_obj_dtor, saved_level_obj_destroy, saved_level_obj_kind, saved_level_obj_data_offset,
    saved_level_obj_data_size, saved_level_obj_level_find, saved_level_obj_respawn, saved_obj_save, saved_obj_load,
    nullptr, nullptr, nullptr,
};

// @gow1 00024738 @gow1 000248d4  a level object record (not linked); `unused1` / `unused2` are passed but not read
void saved_level_obj_construct(SavedLevelObj* s, u16 handler_id, const engine::Mat4* place, const char* name,
                               s16 clip, s16 unused1, s16 unused2, u32 anim_flags, f32 anim_time, f32 anim_rate,
                               u8 script_anim, u16 entity_id, s16 push_pull, s16 breakable, s16 io_csm,
                               s16 state) {
    (void)unused1;
    (void)unused2;
    s->link.next = nullptr;
    s->link.prev = nullptr;
    s->vt = &g_saved_obj_vt;
    s->vt = &g_saved_level_obj_vt;
    s->name_hash = engine::name_hash(name, 0);
    s->anim_time = anim_time;
    s->handler_id = handler_id;
    s->entity_id = entity_id;
    s->clip = clip;
    s->anim_rate = anim_rate;
    s->anim_flags = anim_flags;
    s->script_anim = script_anim;
    s->push_pull = push_pull;
    s->breakable = breakable;
    s->io_csm = io_csm;
    s->state = state;
    s->save_point = sdk::stricmp(name, "goSavePoint") == 0;
    place_pack(place, &s->pos[0], &s->pos[1], &s->pos[2], &s->scale, &s->quat[0], &s->quat[1], &s->quat[2],
               &s->quat[3]);
}

// @gow1 0001a71c  a level object record from pools[10] (the size argument is not used)
void* saved_level_obj_alloc(u32) { return mem::pool_alloc(g_script_entity_lists.pools[10].get()); }
// @gow1 0001a74c  a spawn record from pools[11] (the size argument is not used)
void* saved_spawn_alloc(u32) { return mem::pool_alloc(g_script_entity_lists.pools[11].get()); }

namespace {

// @gow1 00018ce8  the word at +0x44 of the first busy animation of the player's layers that has one
// (who started it; 0: none)
u32 anim_player_starter(engine::Obj* anim) {
    for (u32 layer = 0; layer != 0xf; ++layer) {
        u8* ch = engine::anim_player_channel(anim, layer);
        if (!ch) continue;
        u8* busy = engine::anim_first_busy(ch);
        if (!busy) continue;
        const u32 who = *reinterpret_cast<const be<u32>*>(busy + 0x44);
        if (who) return who;
    }
    return 0;
}

// the instance's first actor handle (top three bits clear) on its handle ring (+0xf4), 0 if none
u32 first_actor_handle(Instance* in) {
    const u32 head = addr_of(in->_f4.get());
    if (!head) return 0;
    for (u32 n = u32(*ptr<be<u32>>(head)); n != head; n = u32(*ptr<be<u32>>(n))) {
        const u32 h = *ptr<be<u32>>(n + 8);
        if ((h & 0xe0000000u) == 0) return h;
    }
    return 0;
}

// the handle table's entry for `h` ({handle, _, object}) when it holds it (else null)
be<u32>* handle_entry(u32 h) {
    auto* e = ptr<be<u32>>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    return u32(e[0]) == h ? e : nullptr;
}

// fctiwz: toward zero, saturating (NaN the most negative)
s32 to_int(f32 v) {
    if (!(v == v)) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}

// the instance's place: its world matrix when it follows a joint (brought up to date), else its local one
const engine::Mat4* instance_place(Instance* in) {
    if (s32(s16(in->joint)) == -1) return &in->local;
    if (u64(in->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(in, engine::g_xform_stamp);
    return &in->world;
}

}  // namespace

// @gow1 00024b84  the saved object of a level entity whose level goes away (`handler`: the level script
// handler it came from). Its instance's behaviours are read in order: an "Enemy1" gives a spawn record
// instead (the behaviour's 8 parameter halfwords, the 4th -1, with the live enemy's state put in; none when
// it is dead); "PushPull", "Breakable", "IO_CSM" (with its chest's open flag) and "SavePoint" give their
// words. Otherwise a level object record: the place, the name, and its animation (clip, time, rate over the
// frame step, flags, started by the scripts).
SavedObj* script_entity_saved_obj(void* handler, ScriptEntity* e) {
    static const s32 k_enemy1 = s8(behavior::find("Enemy1"));
    static const s32 k_push_pull = s8(behavior::find("PushPull"));
    static const s32 k_breakable = s8(behavior::find("Breakable"));
    static const s32 k_io_csm = s8(behavior::find("IO_CSM"));
    static const s32 k_save_point = s8(behavior::find("SavePoint"));
    auto* h = static_cast<LevelScriptObj*>(handler);
    Instance* in = e->instance.get();
    const u16 id = e->id;
    s32 type = -1;
    s32 push_pull = -1, breakable = -1, io_csm = -1, state = 0;
    for (u32 link = addr_of(in->children[engine::child_slot(23)].get()); link; link = u32(*ptr<be<u32>>(link))) {
        // the child object starts 4 bytes before its ObjHdr (its sibling link at +0x18)
        u8* child = link == 0x14 ? nullptr : ptr<u8>(link - 0x18);
        const u32 bd = *reinterpret_cast<be<u32>*>(child + 0x20);   // its behaviour: +4 data, +8 type
        if (!bd) continue;
        type = s8(*ptr<u8>(bd + 8));
        const auto* data = ptr<be<u32>>(u32(*ptr<be<u32>>(bd + 4)));
        if (type == k_enemy1) {
            be<u16> params[8];
            std::memcpy(params, data, sizeof params);
            params[3] = 0xffff;
            const u32 hd = first_actor_handle(in);
            if ((hd & 0xe0000000u) == 0) {
                be<u32>* entry = handle_entry(hd);
                if (entry && u32(entry[2]) != 0) {
                    u8* actor = ptr<u8>(u32(entry[2]));
                    params[6] = u16(to_int(f32(*reinterpret_cast<be<f32>*>(actor + 0x164)) + 0.5f));
                    u8* st = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(actor + 0x19c)));
                    const u32 fl = *reinterpret_cast<be<u16>*>(st + 0x6e);
                    if (fl & 0x200) return nullptr;   // (dead: nothing kept)
                    if (fl & 4) {
                        params[4] = 0;
                    } else if (fl & 2) {
                        params[4] = 1;
                    } else if (fl & 0x20) {
                        params[4] = 2;
                        params[5] = *reinterpret_cast<be<u16>*>(st + 0x7a);
                    } else {
                        params[4] = *reinterpret_cast<be<u16>*>(st + 0x78);
                        if (u32(params[4]) == 2) params[4] = 0;
                    }
                    if (engine::vcall<u32>(actor, 26) != 0) params[4] = 5;
                    params[1] = *reinterpret_cast<be<u16>*>(st + 0x7c);
                    reinterpret_cast<u8*>(&params[7])[0] = actor[0x338];
                }
            }
            const engine::Mat4* place = instance_place(in);
            auto* s = static_cast<SavedSpawn*>(saved_spawn_alloc(0x34));
            saved_spawn_construct(s, h->id, place, params, id);
            if (s) return s;
            break;   // (none: the level object record with what was read so far)
        }
        if (type == k_push_pull) {
            state = s32(data[1]);
            push_pull = s32(data[0]);
        } else if (type == k_io_csm) {
            state = s32(data[1]);
            io_csm = s32(data[0]);
            const u32 hd = first_actor_handle(in);
            if ((hd & 0xe0000000u) == 0) {
                be<u32>* entry = handle_entry(hd);
                if (entry && u32(entry[2]) != 0 &&
                    engine::chest_state(ptr<engine::Chest>(u32(entry[2])))[0] != 0)
                    state |= 0x8000;
            }
        } else if (type == k_breakable) {
            breakable = s32(data[0]);
        } else if (type == k_save_point) {
            state = s32(data[0]);
        }
    }

    s16 clip = -1;
    u32 anim_flags = 0;
    f32 anim_time = 0.0f, anim_rate = 1.0f;
    u8 script_anim = 0;
    const u32 anim_link = addr_of(in->children[engine::child_slot(3)].get());
    if (anim_link && anim_link != 0x14) {
        engine::Obj* ap = engine::obj_from_link(ptr<void>(anim_link));
        const s32 c = anim_player_clip(ap);
        anim_time = engine::anim_player_time(ap);
        const f32 rate = *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(ap) + 0x3c);
        const f32 step = g_0052b750;
        if (type == -1) {
            ScriptParam& p = *reinterpret_cast<ScriptParam*>(reinterpret_cast<u8*>(h) + 0xd8);
            if (s32(p.code) != -1) {
                g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(h);
                p.value = engine::script_eval(&h->code, u32(h->code) + u32(s32(p.code)), engine::kScriptInt);
            }
            anim_flags = u32(p.value) == 0x2a ? 0xffffffffu : engine::anim_player_flags(ap);
        } else {
            anim_flags = engine::anim_player_flags(ap);
        }
        anim_rate = (rate * step) / step;
        clip = s16(c);
        script_anim = anim_player_starter(ap) == addr_of(&g_script_entity_lists.owner_vt);
    }
    const engine::Mat4* place = instance_place(in);
    const u16 handler_id = h->id;
    const char* name = reinterpret_cast<const char*>(in->def.get()) + 0xc;
    auto* s = static_cast<SavedLevelObj*>(saved_level_obj_alloc(0x40));
    saved_level_obj_construct(s, handler_id, place, name, clip, s16(io_csm), s16(push_pull), anim_flags,
                              anim_time, anim_rate, script_anim, id, s16(push_pull), s16(breakable),
                              s16(io_csm), s16(state));
    return s;
}

}  // namespace gowc::game
