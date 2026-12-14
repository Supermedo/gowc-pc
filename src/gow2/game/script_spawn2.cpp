// SuperMedo God of War Collection PC - decompiled GOW2: instances the scripts make (GOW1
// src/gow1/game/script_spawn.cpp script_spawn 0x21920 / hero_spawn 0x220d8 / script_entity_add 0x20c2c /
// script_entity_of 0x202a0, behaviours.cpp level_script_groups 0xdbf2c). GOW2's spawn takes the level to enter
// as an argument (or the zone level), stacks the instances being made on class 1 (+0xd8, count byte +0x118),
// and an entity only joins a group its level owns.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include "gow1/core/trig.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/saved_level_obj.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/level_system2.h"
#include "gow2/harness/harness_gow2.h"
#include "sdk/libc.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
#else
#include <execinfo.h>
static inline unsigned short RtlCaptureStackBackTrace(unsigned long, unsigned long max_n, void** bt, unsigned long*) {
    int n = ::backtrace(bt, int(max_n));
    return n > 0 ? static_cast<unsigned short>(n) : 0;
}
#endif

namespace gowc::engine { void instance_def_release2(Instance* in); }   // 0x24ea98 (instance_put2.cpp)
namespace gowc::game { void entity_release2(gowc::u32 e); }   // 0x14c04 (script_frame2.cpp)
namespace gowc::game { void entity_pool2_free2(void* p); }   // 0x18654 (entity_pools2.cpp)
namespace gowc::game { void script_entity_drop2(gowc::u32 entity); }   // 0x205c8 (below)

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_0058c6d0[0x4e4];             // the visited records: +0x3ec and +0x468 (0x7c each, +0x78 the level)
extern gowc::be<gowc::u32> g_00575200[15];     // the entity pools (script_entities2.cpp): [1] groups, [2] entities
extern gowc::u8 g_00575260[8];                 // the game's own group list (GOW1 owner_list)
extern gowc::be<gowc::u32> g_005752a8;         // the player instance (GOW1 .player)
extern gowc::be<gowc::u32> g_00575270;         // the followed entity (.followed)
extern gowc::be<gowc::u32> g_005752d0;         // 1 while a new entity's triggers are reported (.spawning)
extern gowc::be<gowc::u32> g_005752dc;         // 1 while a spawn runs (._f8)
extern gowc::u8 g_0057527c[8];                 // the listeners waiting for entities (GOW1 list_539520)
// not decompiled yet (GOW2)
extern gowc::u8 g_0057529c[8];                 // gone defs list head (GOW1 .gone_defs)
extern gowc::be<gowc::u32> g_005752b4;         // its node pool (GOW1 pool_c8)
extern gowc::u8 g_00577c30[0x278];              // the game flow's block: +0xa0 the game object
// player_entity_thaw2's level start (a nonzero name)
extern gowc::u8 g_0057524c[0x5c];   // list heads (script_handlers2.cpp): +0x28 the polled objects (GOW1 list_539518)
extern gowc::be<gowc::u32> g_00572178;         // the object whose code runs (GOW1 eval_obj)
extern gowc::be<gowc::u32> g_00577968;         // the player
}

namespace gowc::behavior {
int find2(const char* type_name);   // 0x25bb7c (hfsm_types2.cpp)
void* create(int index);            // 0x25ba80 (the type's data size; src/engine/core/behavior_registry.cpp)
}

namespace gowc::engine {
bool named_exists2(const char* name, u8* level);   // 0x232fd0 (named_find.cpp)
void* find_named2(const char* name, u8* level);    // 0x23301c
Instance* instance_from_def2(const ObjDef* def);   // 0x24ec34 (instance2.cpp)

// @gow2 0022db80 @gow2 0022dcc4  GOW1 hfsm_def_init 0x13b8c8 (GOW2's def id is 0x14, its type found with find2): a def made by
// the game (owned by its Hfsm): the behaviour type by name, with a copy of data; a name that is no behaviour type
// is looked up as an object (kind 0 when it is one)
// @lib gow2 0036ade0 memcpy
void hfsm_def_init2(HfsmDef* d, const char* name, const void* data, u16 flags) {
    d->id = 0x14;
    const int type = behavior::find2(name);
    d->type = s8(type);
    if (s8(type) == -1) {
        u32 found = 0;
        const s32 v = find_named_s(name, &found);
        if (found) {
            d->type = s8(v);
            d->kind = 0;
        }
    } else {
        const u32 size = u32(reinterpret_cast<std::uintptr_t>(behavior::create(s8(type))));
        d->kind = 1;
        if (size != 0 && data) {
            void* copy = mem::heap_alloc(mem::heap_current(), size, 8);
            d->data = static_cast<u8*>(copy);
            std::memcpy(copy, data, size);
            d->flags = flags;
            d->owned = 1;
            return;
        }
    }
    d->flags = flags;
    d->data = nullptr;
    d->owned = 1;
}

}  // namespace gowc::engine

namespace gowc::game {
s32 listener_takes2(u32 obj, u32 id);   // 0x1db04 (script_handlers2.cpp)
void script_entity_pos2(engine::Vec4* out, u32 entity);   // 0x1a33c (script_frame2.cpp)
engine::Mat4* handler_place2(engine::Mat4* out, u8* o);   // 0x294b4 (act_level_obj2.cpp)
u32 script_entity_saved_obj2(u32 level, ScriptEntity* e);   // 0x27ed4 (saved_obj2.cpp)
void handler_links_fire2(LevelScriptObj* o, ScriptEntity* e);   // 0x24f74 (script_handlers2.cpp)
bool fader_count_due2();                                  // 0x152b0 (follow_cam2.cpp)
void follow_volume_add_named2(const char* name, s32 kind, f32 w);   // 0x59704 (follow_cam2.cpp)
void hero_cam_follow_place2(const engine::Mat4* from, const engine::Mat4* to, const char* volume);   // 0x59b70
}  // namespace gowc::game

namespace gowc::game {

void instance_saved_children_release2(engine::Instance* in);   // 0x185ac below
void script_group_deactivate2(ScriptGroup* g);                 // 0x29378 below
ScriptEntity* script_entity_of2(u32 instance, ListHead** groups_out);   // 0x20694 below

// @gow2 000205dc  GOW1 script_instance_callback 0x201e8: a script entity's instance callback: events 0x79 / 0x7a are
// ignored; 0x7b (the instance goes) drops the callback, lets go of its saved children and the entity. An entity
// whose instance is already gone hears nothing
void script_instance_callback2(engine::Instance* in, u32 event, u32 arg) {
    if (arg && !*ptr<be<u32>>(arg + 0x18)) return;
    const u32 type = *ptr<be<u16>>(event);
    if (type == 0x79 || type == 0x7a || type != 0x7b) return;
    engine::instance_set_callback(in, nullptr, 0);
    instance_saved_children_release2(in);
    if (arg) script_entity_drop2(arg);
}

// @gow2 00018ff8  (GOW1 script_entity_return 0x19878) the entity back with its group's level (world: the world level
// it is in): a saved entity's instance made again (in the level its object names, found first when it has none; the
// object then destroyed; no id: frozen, 0x10), else its instance (when it has one and no level) gets the script
// callback again
void script_entity_return2(ScriptEntity* e, void* world) {
    auto* saved = reinterpret_cast<SavedObj*>(e->obj.get());
    if (!saved) {
        if (e->instance && !e->level) engine::instance_set_callback(e->instance.get(), script_instance_callback2, addr_of(e));
        return;
    }
    void* level = e->level.get();
    if (!level) {
        level = saved->vt->level_find(saved, world);
        e->level = level;
        saved = reinterpret_cast<SavedObj*>(e->obj.get());
    }
    engine::Instance* in = saved->vt->respawn(saved, level, &e->joint, &e->id);
    if (std::getenv("GOWC_GRPLOG")) {   // (n1 test aid: a saved entity made again)
        const u32 d = in ? u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0x1c)) : 0u;
        std::fprintf(stderr, "[grp] return entity %08x level %08x -> inst %08x [%s] id %u\n", addr_of(e), addr_of(level), addr_of(in),
                     d ? ptr<const char>(d + 8) : "-", u32(u16(e->id)));
    }
    e->instance = in;
    if (in) {
        engine::instance_set_callback(in, script_instance_callback2, addr_of(e));
        if (auto* o = reinterpret_cast<SavedObj*>(e->obj.get())) o->vt->destroy(o);
        e->obj = nullptr;
    }
    if (u16(e->id) == 0) e->flags = 0x10u;
}

// @gow2 0001916c  (GOW1 script_group_activate 0x199ec) the group's level is active again: each entity back, the group
// active
void script_group_activate2(ScriptGroup* g) {
    void* world = reinterpret_cast<engine::NodeLevel*>(g->owner.get())->parent.get();
    for (ListHead* n = g->entities.next.get(); n != &g->entities; n = n->next.get())
        script_entity_return2(reinterpret_cast<ScriptEntity*>(n), world);
    g->active = 1;
}

// GOW2 0x14e00 is GOW1's script_entity_unclaim (src/gow1/game/script_spawn.cpp, tagged there; not in the GOW2
// build): 1 when the game made the entity (no level); else it forgets its level and gives 0
namespace {
u32 entity_unclaim2(ScriptEntity* e) {
    if (!e->level) return 1;
    e->level = nullptr;
    return 0;
}
}  // namespace

// @gow2 00018f14  (GOW1 script_group_level_gone 0x19794) the group's level is gone: the entities the game made are
// dropped (their callbacks off, unlinked, released and given back to entity pool 2); the others forget the level; the
// group has no owner
void script_group_level_gone2(ScriptGroup* g) {
    ListHead* head = &g->entities;
    for (ListHead* n = head->next.get(); n != head;) {
        ListHead* next = n->next.get();
        auto* e = reinterpret_cast<ScriptEntity*>(n);
        if (entity_unclaim2(e)) {
            if (e->instance) engine::instance_set_callback(e->instance.get(), nullptr, 0);
            ListHead* prev = n->prev.get();
            prev->next = n->next;
            ListHead* after = n->next.get();
            n->next = nullptr;
            after->prev = prev;
            n->prev = nullptr;
            entity_release2(addr_of(e));
            entity_pool2_free2(e);
        }
        n = next;
    }
    g->owner = nullptr;
}

// @gow2 000293e0  (GOW1 script_group_level_message 0x25550) a script group's level callback, heard only while the game
// object's +0x3a8 is set: 0x79 the level active (an inactive group activated), 0x7a inactive (an active group
// deactivated), 0x7b gone (the callback dropped)
void script_group_level_message2(engine::InstanceLevel* l, void* msg, u32 group) {
    const u32 game = *reinterpret_cast<be<u32>*>(g_00577c30 + 0xa0);
    if (!u32(*ptr<be<u32>>(game + 0x3a8)) || !group) return;
    auto* g = ptr<ScriptGroup>(group);
    if (std::getenv("GOWC_LVLLOG")) {   // (n1 test aid: a script group's level going active / inactive / away, and why)
        const u32 ld = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(l) + 0x7c));   // its definition (name +0x34)
        std::fprintf(stderr, "[group] msg %x level %08x [%.24s] group %08x active %u\n", u32(u16(*static_cast<const be<u16>*>(msg))), addr_of(l),
                     ld ? ptr<const char>(ld + 0x34) : "?", group, u32(g->active));
        void* bt[14];
        const unsigned short n = RtlCaptureStackBackTrace(0, 14, bt, nullptr);
        std::fprintf(stderr, "[group] bt");
        for (unsigned short i = 0; i < n; i++) std::fprintf(stderr, " %p", bt[i]);
        std::fprintf(stderr, "\n");
    }
    switch (u16(*static_cast<const be<u16>*>(msg))) {
    case 0x79:
        if (!u32(g->active)) script_group_activate2(g);
        return;
    case 0x7a:
        if (u32(g->active)) script_group_deactivate2(g);
        return;
    case 0x7b:
        engine::instance_level_set_callback(l, 0, 0);
        script_group_level_gone2(g);
        return;
    default:
        return;
    }
}

// @gow2 00014cb0  (GOW1 script_entity_end 0x158b8; GOW2's flags are one bit lower) the entity ends this frame (1: 2)
// or is removed on the next (0: 4)
void script_entity_end2(ScriptEntity* e, u32 ending) { e->flags = u32(e->flags) | (ending ? 2u : 4u); }

// @gow2 00018504  (GOW1 saved_child_release 0x18eb0) an HFSM child's saved record let go (only one in use, +9): the
// child told (its slot 7 with 0) and the record back to pools[0]
void saved_child_release2(u8* child) {
    auto& rec_ref = *reinterpret_cast<be<u32>*>(child + 0x20);
    u8* rec = ptr<u8>(u32(rec_ref));
    if (!rec || rec[9] == 0) return;
    engine::vcall<void>(child, 7, 0u);
    rec_ref = 0;
    *reinterpret_cast<be<u32>*>(rec + 4) = 0;
    mem::pool_free(ptr<mem::Pool>(u32(g_00575200[0])), rec);
}

// GOW2's HFSM class (GOW1 class 23)
constexpr u32 kClassHfsm2 = 20;

// @gow2 000185ac  (GOW1 instance_saved_children_release 0x18f58) every HFSM child of the instance lets its saved
// record go (the child starts 0x18 before its sibling link)
void instance_saved_children_release2(engine::Instance* in) {
    for (u32 link = addr_of(in->children[engine::child_slot(kClassHfsm2)].get()); link; link = u32(*ptr<be<u32>>(link)))
        saved_child_release2(link == 0x14 ? nullptr : ptr<u8>(link - 0x18));
}

// @gow2 00020c90  (GOW2 only; break_record_finish2) an instance let go by the scripts: the script callback keeps no
// entity; its entity (if any) ends this frame, and one neither from a level nor flagged 0x20 also loses the
// instance callback. Always 1.
u32 script_instance_release2(engine::Instance* in) {
    auto cb = engine::instance_get_callback(in, nullptr);
    if (cb == script_instance_callback2) engine::instance_set_callback(in, cb, 0);
    ScriptEntity* e = script_entity_of2(addr_of(in), nullptr);
    if (!e) return 1;
    if (!e->level && !(u32(e->flags) & 0x20)) engine::instance_set_callback(in, nullptr, 0);
    script_entity_end2(e, 1);
    return 1;
}

// @gow2 0002927c  GOW1 script_entity_save 0x253ec: an entity's instance put away: its saved object made (0x27ed4),
// the instance's callback dropped, its HFSM children's records let go and its definition handed back
SavedObj* script_entity_save2(u32 level, ScriptEntity* e) {
    auto* saved = ptr<SavedObj>(script_entity_saved_obj2(level, e));
    engine::Instance* in = e->instance.get();
    engine::instance_set_callback(in, nullptr, 0);
    instance_saved_children_release2(in);
    engine::instance_def_release2(in);
    return saved;
}

// @gow2 00020f6c  GOW1 script_player_drop 0x209a4: the player's script entity dropped (unlinked, released and given
// back to entity pool 2), the instance's callback cleared, its HFSM children's records let go and its definition
// handed back; no player and nothing followed
void script_player_drop2() {
    const u32 player = g_005752a8;
    if (!player) return;
    ScriptEntity* e = script_entity_of2(player, nullptr);
    auto* l = reinterpret_cast<ListHead*>(e);
    l->prev->next = l->next;
    ListHead* next = l->next.get();
    l->next = nullptr;
    next->prev = l->prev;
    l->prev = nullptr;
    entity_release2(addr_of(e));
    entity_pool2_free2(e);
    auto* in = ptr<engine::Instance>(u32(g_005752a8));
    engine::instance_set_callback(in, nullptr, 0);
    instance_saved_children_release2(ptr<engine::Instance>(u32(g_005752a8)));
    engine::instance_def_release2(ptr<engine::Instance>(u32(g_005752a8)));
    g_00575270 = 0u;
    g_005752a8 = 0u;
}

// @gow2 000292ec  GOW1 script_entity_put_away 0x2545c: an entity of a level that goes inactive: one with a level and
// an instance keeps a saved object instead of the instance (none made: it ends)
void script_entity_put_away2(ScriptEntity* e) {
    if (!e->level || !e->instance) return;
    SavedObj* saved = script_entity_save2(addr_of(e->level.get()), e);
    e->obj = reinterpret_cast<ScriptObj*>(saved);
    e->instance = nullptr;
    if (!saved) script_entity_end2(e, 1);
}

// @gow2 00029378  GOW1 script_group_deactivate 0x254e8: the group's level is inactive: each entity put away, the
// group inactive
void script_group_deactivate2(ScriptGroup* g) {
    for (ListHead* n = g->entities.next.get(); n != &g->entities; n = n->next.get())
        script_entity_put_away2(reinterpret_cast<ScriptEntity*>(n));
    g->active = 0;
}

// @gow2 000207d0  (GOW1 script_instance_remove 0x20438) a script instance removed at once (it must still have the
// script callback, which is cleared): without an entity its saved children go, it is deactivated and noted on the
// gone defs; an entity from a level (or one in the game's own groups) ends this frame, the same, marked 8; any
// other is removed next frame. 1: deactivated here
u32 script_instance_remove2(engine::Instance* in) {
    if (engine::instance_get_callback(in, nullptr) != script_instance_callback2) return 0;
    engine::instance_set_callback(in, nullptr, 0);
    ListHead* groups = nullptr;
    ScriptEntity* e = script_entity_of2(addr_of(in), &groups);
    auto deactivate = [in] {
        instance_saved_children_release2(in);
        engine::ObjClass* m = engine::obj_class_by_index(u16(reinterpret_cast<engine::ObjHdr*>(in)->id));
        m->vt->deactivate(m, in);
    };
    if (!e) {
        deactivate();
        auto* n = static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_005752b4))));
        auto* head = g_0057529c;
        *reinterpret_cast<be<u32>*>(n + 8) = addr_of(in);
        const u32 last = *reinterpret_cast<be<u32>*>(head + 4);
        *reinterpret_cast<be<u32>*>(n + 0) = addr_of(head);
        *reinterpret_cast<be<u32>*>(head + 4) = addr_of(n);
        *reinterpret_cast<be<u32>*>(n + 4) = last;
        *ptr<be<u32>>(last) = addr_of(n);
        return 1;
    }
    if (e->level || groups == reinterpret_cast<ListHead*>(g_00575260)) {
        script_entity_end2(e, 1);
        deactivate();
        e->flags = u32(e->flags) | 8u;
        return 1;
    }
    script_entity_end2(e, 0);
    return 0;
}

// @gow2 00020b6c  (GOW1 hfsm_used_up 0x207b4) an HFSM (an HFSM child of a script instance) is used up: an entity
// the game made (and not marked 0x20) ends at once (the instance loses the script callback); else the HFSM's saved
// record is let go and, once no HFSM child of the instance keeps one, the instance is removed. Its result (else 0)
u32 hfsm_used_up2(engine::Hfsm* h) {
    auto* in = ptr<engine::Instance>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(h) + 0x1c)));
    if (static const bool dl = std::getenv("GOWC_PEGDIE") != nullptr; dl) {   // (PC test aid, b186: which way the used-up goes)
        ScriptEntity* e = script_entity_of2(addr_of(in), nullptr);
        std::fprintf(stderr, "[pegdie] usedup hfsm %08x in %08x cb %d entity %08x level %08x flags %08x\n", addr_of(h), addr_of(in),
                     engine::instance_get_callback(in, nullptr) == script_instance_callback2 ? 1 : 0, addr_of(e),
                     e ? addr_of(e->level.get()) : 0u, e ? u32(e->flags) : 0u);
    }
    if (engine::instance_get_callback(in, nullptr) != script_instance_callback2) return 0;
    if (ScriptEntity* e = script_entity_of2(addr_of(in), nullptr); e && !e->level && !(u32(e->flags) & 0x20)) {
        script_entity_end2(e, 1);
        engine::instance_set_callback(in, nullptr, 0);
        return 0;
    }
    saved_child_release2(reinterpret_cast<u8*>(h));
    for (u32 link = addr_of(in->children[engine::child_slot(kClassHfsm2)].get()); link; link = u32(*ptr<be<u32>>(link))) {
        const u8* child = link == 0x14 ? nullptr : ptr<u8>(link - 0x18);
        if (u32(*reinterpret_cast<const be<u32>*>(child + 0x20)) != 0) return 0;
    }
    return script_instance_remove2(in);
}

}  // namespace gowc::game

namespace gowc::game {
void hero_stats_start2(u8* p);   // 0x8e9dc (hero_stats2.cpp)
}  // namespace gowc::game

namespace gowc::game {

u8* level_perm_or_innermost2();   // 0x40cbc (level_system.cpp)

using engine::Instance;
using engine::ObjClass;
using engine::ObjHdr;

namespace {
ObjClass* cls(u32 i) { return engine::obj_class_by_index(i); }
ObjClass* class_of(ObjHdr* o) { return cls(u16(o->id)); }
// a level object (its ObjHdr at +4) entered / its class by the half at +6
ObjClass* level_class(u32 level) { return cls(u16(*ptr<be<u16>>(level + 6))); }
// the instance level an instance belongs to (class 1's slot 0x50), and the world level it was made in (+0x88)
u32 level_of(u32 in) {
    ObjClass* c1 = cls(engine::kClassInstance);
    return addr_of(c1->vt->slot_50(c1, ptr<ObjHdr>(in)));
}
u32 world_level_of(u32 level) { return *ptr<be<u32>>(level + 0x88); }
ListHead* list_at(u32 a) { return ptr<ListHead>(a); }
}  // namespace

// @gow2 000f4648  GOW1 visited_record_of 0xdbec0: the record of a level entered (null: none, or the permanent /
// innermost level itself)
u8* visited_record_of2(u32 level) {
    if (addr_of(level_perm_or_innermost2()) == level) return nullptr;
    if (u32(*reinterpret_cast<be<u32>*>(g_0058c6d0 + 0x464)) == level) return g_0058c6d0 + 0x3ec;
    if (u32(*reinterpret_cast<be<u32>*>(g_0058c6d0 + 0x4e0)) == level) return g_0058c6d0 + 0x468;
    return nullptr;
}

// @gow2 000f46b4  GOW1 level_script_groups 0xdbf2c: a world level's script entity groups: its record's list 0
// (+0x20), else the game's own list
ListHead* level_script_groups2(u32 level) {
    if (u8* r = visited_record_of2(level)) return reinterpret_cast<ListHead*>(r + 0x20);
    return reinterpret_cast<ListHead*>(g_00575260);
}

// (PC test aid; warp-file "entities <id|->"): every script entity in the groups of the two
// visited-level records and the game's own list, or only those with that id: its instance's definition, id, flags
void script_entities_dump2(s32 id) {
    const u32 lists[3] = {u32(*reinterpret_cast<be<u32>*>(g_0058c6d0 + 0x464)) ? addr_of(g_0058c6d0 + 0x3ec + 0x20) : 0u,
                          u32(*reinterpret_cast<be<u32>*>(g_0058c6d0 + 0x4e0)) ? addr_of(g_0058c6d0 + 0x468 + 0x20) : 0u,
                          addr_of(g_00575260)};
    for (u32 k = 0; k < 3; ++k) {
        if (!lists[k]) continue;
        ListHead* groups = ptr<ListHead>(lists[k]);
        for (ListHead* n = groups->next.get(); n && n != groups; n = n->next.get()) {
            auto* g = reinterpret_cast<ScriptGroup*>(n);
            for (ListHead* m = g->entities.next.get(); m && m != &g->entities; m = m->next.get()) {
                auto* e = reinterpret_cast<ScriptEntity*>(m);
                if (id >= 0 && s32(u16(e->id)) != id) continue;
                const u32 in = addr_of(e->instance.get());
                const u32 d = in ? u32(*ptr<be<u32>>(in + 0x1c)) : 0u;
                std::fprintf(stderr, "entity list %u group %08x owner %08x active %u: %08x [%s] inst %08x id %d flags %x obj %08x\n", k,
                             addr_of(g), addr_of(g->owner.get()), u32(g->active), addr_of(e), d ? ptr<const char>(d + 8) : "-", in,
                             s32(u16(e->id)), u32(e->flags), addr_of(e->obj.get()));
            }
        }
    }
    std::fprintf(stderr, "entities done\n");
}

// @gow2 00020694  GOW1 script_entity_of 0x202a0: the entity of an instance (0: none), in the group of its level
// among the groups of the level's world level; the group list goes to *groups_out when asked
ScriptEntity* script_entity_of2(u32 instance, ListHead** groups_out) {
    if (!instance) return nullptr;
    const u32 level = level_of(instance);
    ListHead* groups = level_script_groups2(world_level_of(level));
    if (groups_out) *groups_out = groups;
    if (!groups) return nullptr;
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (addr_of(g->owner.get()) != level) continue;
        for (ListHead* m = g->entities.next.get(); m != &g->entities; m = m->next.get()) {
            auto* e = reinterpret_cast<ScriptEntity*>(m);
            if (addr_of(e->instance.get()) == instance) return e;
        }
        return nullptr;
    }
    return nullptr;
}

// @gow2 0002045c  GOW1 script_instance_drop 0x20068: the script entity of `in` let go: in the groups of the world
// level its instance level was made in, the group of that instance level (groups without an owner skipped); its
// entity for `in` (if any) unlinked, the instance given the script callback back (argument 0), the entity released
// and given back to pool 2. Only the first matching group is searched. Checked against the asm.
void script_instance_drop2(u32 in) {
    const u32 level = level_of(in);
    ListHead* groups = level_script_groups2(world_level_of(level));
    if (!groups) return;
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (!g->owner || addr_of(g->owner.get()) != level) continue;
        ListHead* list = &g->entities;
        for (ListHead* m = list->next.get(); m != list; m = m->next.get()) {
            auto* e = reinterpret_cast<ScriptEntity*>(m);
            if (addr_of(e->instance.get()) != in) continue;
            engine::instance_set_callback(ptr<Instance>(in), script_instance_callback2, 0);
            ListHead* prev = e->link.prev.get();
            prev->next = e->link.next.get();
            ListHead* next = e->link.next.get();
            e->link.next = nullptr;
            next->prev = prev;
            e->link.prev = nullptr;
            entity_release2(addr_of(e));
            entity_pool2_free2(e);
            return;
        }
        return;
    }
}

// @gow2 000205c8  GOW1 script_entity_drop 0x201d4: an entity's instance (+0x18, if any) let go. Checked against the asm.
void script_entity_drop2(u32 entity) {
    if (const u32 in = *ptr<be<u32>>(entity + 0x18)) script_instance_drop2(in);
}

// @gow2 000211c0  an instance's entity id (+0x22); 0xffff without an entity
s32 script_entity_id_of2(u32 instance) {
    const ScriptEntity* e = script_entity_of2(instance, nullptr);
    return e ? s32(u16(e->id)) : 0xffff;
}

// @gow2 00022e18  GOW1 script_instance_handler 0x20f9c: the level script handler that made an instance: an entity
// from a level gives its level; a game-made one's saved object (+0x1c) is asked for it (slot 0x14) in the instance's
// world level (0: none)
LevelScriptObj* script_instance_handler2(u8* in) {
    ScriptEntity* e = script_entity_of2(addr_of(in), nullptr);
    if (!e) return nullptr;
    if (e->level) return static_cast<LevelScriptObj*>(e->level.get());
    auto* o = reinterpret_cast<SavedObj*>(e->obj.get());
    if (!o) return nullptr;
    return static_cast<LevelScriptObj*>(o->vt->level_find(o, ptr<void>(world_level_of(level_of(addr_of(in))))));
}

// @gow2 00019644  GOW1 script_group_alloc 0x19ea0 (the size argument is not used)
ScriptGroup* script_group_alloc2(u32) { return static_cast<ScriptGroup*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[1])))); }

// @gow2 00019674  GOW1 script_entity_alloc 0x19ed0 (the size argument is not used)
ScriptEntity* script_entity_alloc2(u32) { return static_cast<ScriptEntity*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[2])))); }

// @gow2 00021254  GOW1 script_entity_add 0x20c2c: the entity at the end of its level's group (a group with no owner
// yet takes the level; one another level owns is passed over); with none, a new group at the end of the world
// level's groups, with the group callback on the level
void script_entity_add2(ScriptEntity* e) {
    const u32 level = level_of(addr_of(e->instance.get()));
    ListHead* groups = level_script_groups2(world_level_of(level));
    auto add_to = [e](ScriptGroup* g) {
        ListHead* last = g->entities.prev.get();
        e->link.next = &g->entities;
        g->entities.prev = &e->link;
        e->link.prev = last;
        last->next = &e->link;
    };
    const u32 key = *ptr<be<u32>>(level + 0x98);
    for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
        auto* g = reinterpret_cast<ScriptGroup*>(n);
        if (u32(g->key) != key) continue;
        if (!g->owner) {
            g->owner = ptr<ScriptGroupOwner>(level);
        } else if (addr_of(g->owner.get()) != level) {
            continue;
        }
        add_to(g);
        return;
    }
    ScriptGroup* g = script_group_alloc2(0x1c);
    script_group_construct(g, ptr<ObjClass>(level));
    {
        void group_log2(const char* what, u32 g);   // (records_save2.cpp, n1 test aid)
        group_log2("new", addr_of(g));
    }
    engine::instance_level_set_callback(ptr<engine::InstanceLevel>(level), bfn<void(engine::InstanceLevel*, void*, u32)>::to_addr(script_group_level_message2), addr_of(g));
    ListHead* last = groups->prev.get();
    groups->prev = &g->link;
    g->link.prev = last;
    g->link.next = groups;
    last->next = &g->link;
    add_to(g);
}

// @gow2 000202d4  GOW1 script_entity_spawn_triggers 0x1d424: a new entity's triggers: the default level's trigger
// shapes at its point (table 3, category 0xff9ce00f) reported as entered while "spawning" is set, then every waiting
// listener that takes the entity's id gets message 1
void trigger_entered2(u32 e, u32 key, s32 sub);   // 0x20154 (script_frame2.cpp)
void script_entity_spawn_triggers2(ScriptEntity* e) {
    g_005752d0 = 1;
    engine::Vec4 pos;
    script_entity_pos2(&pos, addr_of(e));
    CollHitList2 hits;
    const s32 n = coll_level_point_query2(3, 0xff9ce00fu, pos, 0, &hits);
    for (s32 i = 0; i < n; ++i) trigger_entered2(addr_of(e), u32(hits.e[i].owner), s32(u32(hits.e[i].mat_id)));
    g_005752d0 = 0;
    ListHead* head = list_at(addr_of(g_0057527c));
    for (ListHead* l = head->next.get(); l != head; l = l->next.get()) {
        auto* o = static_cast<ScriptObj*>(reinterpret_cast<ValueNode*>(l)->value.get());
        if (listener_takes2(addr_of(o), u16(e->id))) o->vt->message(o, e, 1);
    }
}

// @gow2 00014ad0 @gow2 0001ae68  (GOW1 script_entity_construct_frozen 0x156e8) an entity at an instance's origin with no id, frozen
// (no trigger checks): GOW2's frozen flag is 0x10 (GOW1 0x20); its tables cleared (_60 to 0xffff)
void script_entity_construct_frozen2(ScriptEntity* e, Instance* in, void* level) {
    e->link.next = nullptr;
    e->link.prev = nullptr;
    e->instance = in;
    e->offset[0] = 0.0f;
    e->offset[3] = 1.0f;
    e->offset[2] = 0.0f;
    e->offset[1] = 0.0f;
    e->timer_refs = 0;
    e->level = level;
    e->flags = 0x10u;
    e->joint = 0;
    e->id = 0;
    e->obj = nullptr;
    for (int i = 0; i < 12; ++i) {
        e->_30[i] = 0;
        e->_78[i] = 0;
        e->_60[i] = 0xffff;
    }
}

// @gow2 00026304  GOW1 script_spawn 0x21920: an instance of the definition `hash` names, placed at xform and
// activated, with the behaviours given (its HFSMs get the new defs and restart; more are made). The level entered
// around it: `level`, else the spawner's instance's level (+0x5c), else none; with `in_zone` the zone level (and
// no level). With an id it gets a script entity on the root joint (its model's, or its first class 15 child's)
// whose triggers are reported at once; otherwise only when make_entity asks, a frozen one.
Instance* script_spawn2(void* spawner, const engine::Mat4* xform, u32 hash, u32 id, s32 make_entity,
                        s32 behaviour_count, const SpawnBehaviour* behaviours, u32 level, s32 in_zone) {
    g_005752dc = 1;
    if (in_zone) {
        const NamedSlot2* zone = level_system2().zone.get();
        const u32 zl = (u32(zone->flags) & kSlot2Loaded) ? addr_of(zone->level.get()) : 0u;
        level = 0;
        level_class(zl)->vt->slot_40(level_class(zl), ptr<ObjHdr>(zl + 4));
    } else {
        if (!level && spawner) level = level_of(*ptr<be<u32>>(addr_of(spawner) + 0x5c));
        if (level) {
            const u32 wl = world_level_of(level);
            level_class(wl)->vt->slot_40(level_class(wl), ptr<ObjHdr>(wl + 4));
        }
    }
    auto* def = static_cast<const engine::ObjDef*>(engine::find_hashed(hash));
    Instance* in = nullptr;
    if (def) {
        if (level) level_class(level)->vt->slot_40(level_class(level), ptr<ObjHdr>(level + 4));
        in = engine::instance_from_def2(def);
        if (in) {
            if (u16(in->state) & engine::kObjStateActive) {
                ObjClass* c = class_of(in);
                c->vt->deactivate(c, in);
            }
            in->local = *xform;
            const u64 stamp = u64(engine::g_xform_stamp) + 1;
            engine::g_xform_stamp = stamp;
            in->_f8 = 0;
            in->stamp = s16(in->joint) == -1 ? stamp : 0;
            // the instance pushed on class 1's stack of instances being made
            u8* c1 = reinterpret_cast<u8*>(cls(engine::kClassInstance));
            const s8 top = s8(c1[0x118] + 1);
            c1[0x118] = u8(top);
            *reinterpret_cast<be<u32>*>(c1 + 0xd8 + top * 4) = addr_of(in);
            u32 link = addr_of(in->children[engine::child_slot(0x14)].get());
            s32 i = 0;
            // the HFSMs it already has take the first behaviours
            auto make_def = [](const SpawnBehaviour& b) {
                const u32 size = u32(reinterpret_cast<std::uintptr_t>(behavior::create(s8(behavior::find2(b.name.get())))));
                auto* d = static_cast<engine::HfsmDef*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[0]))));
                u8* data = nullptr;
                if (size != 0) {
                    data = reinterpret_cast<u8*>(d) + 0x10;
                    std::memcpy(data, b.data.get(), size);
                }
                engine::hfsm_def_init2(d, b.name.get(), nullptr, 0);
                d->data = data;
                return d;
            };
            if (std::getenv("GOWC_SPAWNLOG") && behaviour_count > 0)   // (PC test aid)
                std::fprintf(stderr, "spawn2: in %08x beh %s type %d hfsm link %08x\n", addr_of(in), behaviours[0].name.get(),
                             s32(s8(behavior::find2(behaviours[0].name.get()))), link);
            if (behaviour_count > 0) {
                while (link) {
                    auto* h = link == 0x14 ? nullptr : ptr<u8>(link - 0x18);
                    engine::HfsmDef* d = make_def(behaviours[i++]);
                    *reinterpret_cast<be<u32>*>(h + 0x20) = addr_of(d);
                    engine::vcall<void>(h, 7, 1u);   // its reset (slot 0x1c)
                    link = u32(*ptr<be<u32>>(link));
                    if (behaviour_count == i) break;
                }
                // the others get new HFSMs
                while (i < behaviour_count) {
                    engine::HfsmDef* d = make_def(behaviours[i++]);
                    ObjClass* hc = cls(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(d) + 2)));
                    ObjHdr* o = hc->vt->create(hc, reinterpret_cast<engine::ObjDef*>(d));
                    const u32 oa = addr_of(o);
                    engine::instance_add_child(in, (oa == 0 || oa == 4) ? nullptr : reinterpret_cast<engine::Obj*>(o));
                }
            }
            c1[0x118] = u8(c1[0x118] - 1);
        }
        if (level) {
            ObjClass* c1 = cls(engine::kClassInstance);
            c1->vt->slot_44(c1);
        }
    }
    if (in) {
        ScriptEntity* e = nullptr;
        if (id != 0) {
            const u32 l15 = addr_of(in->children[engine::child_slot(15)].get());
            u16 joint;
            if (l15 && l15 != 0x14) {
                const u32 draw = u32(*ptr<be<u32>>(l15 - 0x14 + 0xe8));
                joint = u16(*ptr<be<u16>>(u32(*ptr<be<u32>>(draw)) + 0x14));
            } else {
                joint = u16(*ptr<be<u16>>(addr_of(in->model.get()) + 0x8a));
            }
            engine::Vec4 origin;
            origin.x = 0.0f;
            origin.y = 0.0f;
            origin.z = 0.0f;
            origin.w = 1.0f;
            e = script_entity_alloc2(0xa8);
            script_entity_construct(e, in, origin, joint, u16(id), spawner);
            script_entity_add2(e);
            script_entity_spawn_triggers2(e);
        } else if (make_entity) {
            e = script_entity_alloc2(0xa8);
            script_entity_construct_frozen2(e, in, spawner);
            script_entity_add2(e);
        }
        engine::instance_set_callback(in, script_instance_callback2, addr_of(e));
        if (level) {
            ObjClass* lc = ptr<ObjClass>(level);
            lc->vt->activate(lc, in);
        } else {
            ObjClass* c = class_of(in);
            c->vt->activate(c, in);
            if (!in_zone) {
                g_005752dc = 0;
                return in;
            }
        }
    } else if (!level && !in_zone) {
        g_005752dc = 0;
        return nullptr;
    }
    ObjClass* w = engine::world_class();
    w->vt->slot_44(w);
    g_005752dc = 0;
    return in;
}

// @gow2 00027118  GOW1 hero_spawn 0x220d8: the hero: once, in the world's default level's "WAD_R_Hero" (entered),
// "goHero" with the "Player" behaviour and script entity id 1 at the origin; its entity starts frozen (0x10) and is
// the one the game follows
void hero_spawn2() {
    if (g_005752a8) return;
    engine::Mat4 xform;
    for (int i = 0; i < 16; ++i) xform.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    SpawnBehaviour player[1];
    player[0].name = "Player";
    player[0].data = nullptr;
    // the world's current default level: the top of its level stack (+0x24 entries of 0xc, index +0x44), the
    // entry's link at index +0xd4 (null: none)
    u8* wb = reinterpret_cast<u8*>(engine::world_class());
    u8* entry = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(wb + 0x24)) + u32(*reinterpret_cast<be<u32>*>(wb + 0x44)) * 0xc);
    const u32 lk = *ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(entry)) + u32(*reinterpret_cast<be<u32>*>(wb + 0xd4)) * 4);
    engine::WorldLevel* wl = engine::level_class_find(ptr<engine::LevelClass>(lk ? lk - 4 : 0), "WAD_R_Hero");
    ObjHdr* wh = &wl->hdr;
    class_of(wh)->vt->slot_40(class_of(wh), wh);
    const u32 hash = engine::name_hash("goHero", 0);
    Instance* in = script_spawn2(nullptr, &xform, hash, 1, 0, 1, player, 0, 0);
    g_005752a8 = addr_of(in);
    ScriptEntity* e = script_entity_of2(addr_of(in), nullptr);
    e->flags = u32(e->flags) | kEntityFrozen;
    g_00575270 = addr_of(e);
    ObjClass* w = engine::world_class();
    w->vt->slot_44(w);
}

// @gow2 0001f850  GOW1 handler_level_name 0x1f7ec: a script object's world level name (its definition's +0x34; past
// a "WAD_" prefix)
// @lib gow2 00372d28 strncmp
const char* handler_level_name2(u32 obj) {
    const u32 wl = world_level_of(level_of(*ptr<be<u32>>(obj + 0x5c)));
    const u32 def = *ptr<be<u32>>(wl + 0x34);
    const char* name = ptr<const char>(def + 0x34);
    if (std::strncmp(name, "WAD_", 4) == 0) name = ptr<const char>(def + 0x38);
    return name;
}

// @gow2 0001fa60  GOW1 start_point_find 0x1f884: the start point (pick mode +0x4c == 1) of a level (null: any level)
// among the polled objects (0x575274 = g_0057524c+0x28, nodes' +8 the object); 0: none
// @lib gow2 00373190 stricmp
u32 start_point_find2(const char* level) {
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x28);
    for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
        const u32 o = *ptr<be<u32>>(addr_of(n) + 8);
        if (level && sdk::stricmp(handler_level_name2(o), level) != 0) continue;
        if (u16(*ptr<be<u16>>(o + 0x4c)) == 1) return o;
    }
    return 0;
}

// @gow2 0002301c  GOW1 handler_camera_select 0x2163c: the camera volume named for a script object taken, inside its
// world level (a cut when a fader count is due)
void handler_camera_select2(u32 obj, const char* volume) {
    if (!volume) return;
    const bool cut = fader_count_due2();
    const u32 wl = world_level_of(level_of(*ptr<be<u32>>(obj + 0x5c)));
    level_class(wl)->vt->slot_40(level_class(wl), ptr<ObjHdr>(wl + 4));
    follow_volume_add_named2(volume, cut ? 1 : 0, 0.0f);
    ObjClass* w = engine::world_class();
    w->vt->slot_44(w);
}

// @gow2 000297b0  GOW1 player_place_at 0x282a8: the player's actor put at a start point; moving faster than 2 (or
// turning, when nearly still) it is turned so that its heading is kept relative to its motion. The actor's matrix
// is at +0x10 (old one +0x50), its velocity at +0xe0/+0xe8, its turn at +0x100/+0x108 (GOW1: 8 lower)
void player_place_at2(u32 obj, const char* volume) {
    const u32 player = u32(g_00577968);
    if (!player) return;
    u8* actor = ptr<u8>(*ptr<be<u32>>(player + 4));
    if (!actor) return;
    auto f = [actor](u32 off) { return f32(*reinterpret_cast<be<f32>*>(actor + off)); };
    engine::Mat4 old;
    std::memcpy(&old, actor + 0x50, sizeof old);
    engine::Mat4 place;
    handler_place2(&place, ptr<u8>(obj));
    f32 vx = f(0xe0), vz = f(0xe8);
    const f32 len = std::sqrt(vz * vz + (vx * vx + 0.0f));
    bool turn;
    if (len < 0.01f) {
        vx = f(0x100);
        vz = f(0x108);
        turn = std::sqrt(vz * vz + (vx * vx + 0.0f)) > 2.0f;
    } else {
        turn = len > 2.0f;
    }
    if (turn) {
        const f32 a = math::atan2_xy(vx, vz);
        const f32 b = math::atan2_xy(-f(0x70), -f(0x78));
        engine::mat_rotate_y(&place, b - a);
    }
    std::memcpy(actor + 0x10, &place, sizeof place);
    engine::vcall<void>(actor, 5, &place);
    hero_cam_follow_place2(&old, &place, volume);
    handler_camera_select2(obj, volume);
    orb::handles_clear_kind(1);
    ScriptEntity* pe = script_entity_of2(*ptr<be<u32>>(addr_of(actor) + 4), nullptr);
    handler_links_fire2(ptr<LevelScriptObj>(obj), pe);
}

// @gow2 0002c110  the player's entity thawed (flag 0x10 off); with a level name (cut at "_clean") its script handler
// (0x1fa60) run for the player: its value code (+0xa8 into the code at +0x60, -1: none) evaluated into +0xac first
// @lib gow2 00372ad8 strcpy
void player_entity_thaw2(const char* name) {
    ScriptEntity* e = script_entity_of2(g_005752a8, nullptr);
    e->flags = u32(e->flags) & ~0x10u;
    if (!name) return;
    char buf[0x80];
    std::strcpy(buf, name);
    if (char* cut = std::strstr(buf, "_clean")) *cut = 0;
    u32 obj = start_point_find2(buf);
    if (std::getenv("GOWC_START_LEVEL")) {   // (PC test aid: the start point taken; n1: GOWC_WARP again)
        std::fprintf(stderr, "start: point %s of %s\n", obj ? ptr<const char>(u32(*ptr<be<u32>>(obj + 0x58))) : "(none)", buf);
        extern bool g_warp_rearm2;   // player2.cpp
        g_warp_rearm2 = true;
    }
    hero_stats_start2(ptr<u8>(u32(g_00577968)));
    // PC harness (no PS3 counterpart): when a harness level_load targets a WAD with no start point (pick mode 1),
    // fall back to an entry point (pick mode 2, level_warp2.cpp:97-112) in that level, then any loaded start point,
    // or leave the hero in place instead of dereferencing obj+0xa8 on null. PS3 path is untouched otherwise.
    if (gowc::harness::gow2_consume_level_load_thaw() && !obj) {
        ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x28);
        for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
            const u32 o = *ptr<be<u32>>(addr_of(n) + 8);
            if (u16(*ptr<be<u16>>(o + 0x4c)) == 2 && sdk::stricmp(handler_level_name2(o), buf) == 0) {
                obj = o;
                break;
            }
        }
        if (!obj) obj = start_point_find2(nullptr);
        if (!obj) {
            std::fprintf(stderr, "[harness] level_load: no start or entry point in %s; leaving hero in place\n", buf);
            return;
        }
    }
    auto& at = *ptr<be<s32>>(obj + 0xa8);
    if (s32(at) != -1) {
        g_00572178 = obj;
        auto* code = ptr<be<u32>>(obj + 0x60);
        *ptr<be<u32>>(obj + 0xac) = engine::script_eval(code, u32(*code) + u32(s32(at)), 3);
    }
    player_place_at2(obj, ptr<const char>(u32(*ptr<be<u32>>(obj + 0xac))));
}

// @gow2 00020e44  (GOW1 script_instance_end 0x208d4, GOW2's own way) a script instance ends: unless its entity already
// ended (flags 0x10) the objects polled for event 6 (list 0x575284, nodes' +8 the object) that take the entity's id
// hear it (message 6, from the entity), and it is marked ended. 1: it had an entity that had not ended
u32 script_instance_end2(engine::Instance* in) {
    ScriptEntity* e = script_entity_of2(addr_of(in), nullptr);
    static const bool endlog = std::getenv("GOWC_ENDLOG") != nullptr;   // (PC test aid, b191: who ends, who hears it)
    if (endlog) {
        const u32 d = in ? u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(in) + 0x1c)) : 0u;
        std::fprintf(stderr, "[end] %s inst %08x entity %08x id %d flags %x\n", d ? ptr<const char>(d + 8) : "-", addr_of(in),
                     addr_of(e), e ? s32(u16(e->id)) : -1, e ? u32(e->flags) : 0u);
    }
    if (!e || (u32(e->flags) & 0x10)) return 0;
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x38);
    for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {   // (the next link read after the call)
        auto* o = ptr<LevelScriptObj>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(n) + 8)));
        if (listener_takes2(addr_of(o), u16(e->id))) {
            if (endlog) std::fprintf(stderr, "[end]   heard by %s\n", o->name.get());
            o->vt->message(o, e, 6);
        }
    }
    e->flags = u32(e->flags) | 0x10;
    return 1;
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00020d4c  an instance the scripts let go (0x20c90), then with `keep_def` handed back to the
// cache of its level (0x24ea98); else deactivated by its class when active and destroyed. Checked against the asm.
void script_instance_drop_c17(engine::Instance* in, s32 keep_def) {
    script_instance_release2(in);
    if (keep_def) {
        engine::instance_def_release2(in);
        return;
    }
    if (u16(in->state) & engine::kObjStateActive) {
        ObjClass* c = class_of(in);
        c->vt->deactivate(c, in);
    }
    ObjClass* c = class_of(in);
    c->vt->destroy(c, in);
}

// @gow2 000213f8  an instance for the scripts by definition name (0x5752dc set while it runs): with
// `existing` the definition's own instance (0x24ec34), else a new object of the definition's class, created and
// activated. It gets the script instance callback (no entity); with an id also a script entity at the origin of
// its root joint (its first class 15 child's, else its model's +0x8a) whose triggers are reported at once (0x202d4).
// Null: no definition or no instance. Checked against the asm.
Instance* script_instance_by_name_c17(const char* name, u32 id, s32 existing) {
    g_005752dc = 1;
    Instance* in = nullptr;
    if (auto* def = static_cast<const engine::ObjDef*>(engine::find_named(name))) {
        if (existing) {
            in = engine::instance_from_def2(def);
        } else {
            ObjClass* c = cls(u16(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(def) + 2)));
            ObjHdr* o = c->vt->create(c, def);
            // (the PS3 activates through the new object's class word with no null check: address 2 when none)
            if (o) {
                ObjClass* oc = class_of(o);
                oc->vt->activate(oc, o);
            }
            in = reinterpret_cast<Instance*>(o);
        }
        if (in) {
            engine::instance_set_callback(in, script_instance_callback2, 0);
            if (id != 0) {
                const u32 l15 = addr_of(in->children[engine::child_slot(15)].get());
                u16 joint;
                if (l15 && l15 != 0x14) {
                    const u32 draw = u32(*ptr<be<u32>>(l15 - 0x14 + 0xe8));
                    joint = u16(*ptr<be<u16>>(u32(*ptr<be<u32>>(draw)) + 0x14));
                } else {
                    joint = u16(*ptr<be<u16>>(addr_of(in->model.get()) + 0x8a));
                }
                engine::Vec4 origin;
                origin.x = 0.0f;
                origin.y = 0.0f;
                origin.z = 0.0f;
                origin.w = 1.0f;   // TOC 0x5392f8
                ScriptEntity* e = script_entity_alloc2(0xa8);
                script_entity_construct(e, in, origin, joint, u16(id), nullptr);
                script_entity_add2(e);
                script_entity_spawn_triggers2(e);
            }
        }
    }
    g_005752dc = 0;
    return in;
}

}  // namespace gowc::game
