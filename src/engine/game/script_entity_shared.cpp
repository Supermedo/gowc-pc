// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the script entity and group constructors both
// games share (moved from src/gow1/game/script_spawn.cpp; from behaviours.cpp).
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/script_entities.h"

namespace gowc::game {

namespace {
void entity_clear_tables(ScriptEntity* e) {
    for (int i = 0; i < 12; ++i) {
        e->_30[i] = 0;
        e->_78[i] = 0;
        e->_60[i] = 0xffff;
    }
}
}  // namespace

// @gow1 0034d8c4 @gow2 0039b550 @gow2 0039b554 @gow2 0039b558 @gow2 0039b56c @gow2 0039b570 @gow2 0039b574 @gow2 0039b598 @gow2 0039b59c  SCR_Entities' factory: nothing to set up
void script_entities_setup() {}

// @gow1 00015648 @gow2 00014a30 @gow1 0001b5fc @gow2 0001b6b8  an entity at a point (in the joint's space) of an instance; it starts on its first frame
void script_entity_construct(ScriptEntity* e, engine::Instance* in, const engine::Vec4& offset, u16 joint, u16 id,
                             void* level) {
    e->link.next = nullptr;
    e->link.prev = nullptr;
    e->instance = in;
    e->offset[0] = f32(offset.x);
    e->offset[3] = f32(offset.w);
    e->offset[1] = f32(offset.y);
    e->offset[2] = f32(offset.z);
    e->timer_refs = 0;
    e->joint = joint;
    e->id = id;
    e->level = level;
    e->flags = kEntityStarting;
    e->obj = nullptr;
    entity_clear_tables(e);
}

// @gow1 00015a2c @gow2 00014e24 @gow1 0001b298 @gow2 0001a638  an empty group for an instance level
void script_group_construct(ScriptGroup* g, engine::ObjClass* level) {
    g->link.prev = nullptr;
    g->link.next = nullptr;
    g->entities.prev = &g->entities;
    g->entities.next = &g->entities;
    g->owner = reinterpret_cast<ScriptGroupOwner*>(level);
    g->key = u32(reinterpret_cast<engine::InstanceLevel*>(level)->_98);
    g->active = u16(level->hdr.state) & engine::kObjStateActive;
}

// (moved from src/gow1/game/behaviours.cpp)
// @gow1 000dc2c0 @gow2 000f517c  an instance marked as present in its level's record: bit (level+0x98) of the record's
// "seen" words (+0x00) tested and set in its "this visit" words (+0x08). 1: it was not seen before
u32 record_mark_instance(VisitedRecord* r, engine::Instance* in) {
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, in));
    u32 n = *reinterpret_cast<be<u32>*>(lvl + 0x98);
    u32 mask = 1u << (n & 31);
    u32 seen = u32(r->words[n >> 5]) & mask;
    r->words[(n >> 5) + 2] = u32(r->words[(n >> 5) + 2]) | mask;
    return seen == 0;
}

// (moved from src/gow1/game/script_misc_b.cpp)
// ---- the script variable tables' slot 0: their names

// @gow1 0034d8a0 @gow2 00382b58 @gow2 0039b578
const char* global_data_name() { return "GlobalData"; }
// @gow1 0034d8a8 @gow2 0039b580
const char* level_data_name() { return "LevelData"; }
// @gow1 0034d8b0 @gow2 0039b588
const char* entity_vars_name() { return "Entity"; }
// @gow1 0034d8b8 @gow2 0039b590
const char* internal3_vars_name() { return "Internal3"; }

// @gow1 000187b8 @gow2 00017960  the Entity table has no readable variables: every read gives 0
void entity_vars_read(engine::ScriptVarTable*, u16, be<u32>* out) { *out = 0u; }


// @gow1 0001b248 @gow1 0001b270 @gow2 0001a5e8 @gow2 0001a610  an empty group read back from a record (no owner level yet, inactive)
void script_group_init(ScriptGroup* g, u32 key) {
    g->link.next = nullptr;
    g->link.prev = nullptr;
    g->entities.next = &g->entities;
    g->entities.prev = &g->entities;
    g->active = 0;
    g->key = key;
    g->owner = nullptr;
}

// @gow1 000db79c @gow2 000f406c  every object of the list destroyed (its slot 1), the head emptied
void object_list_destroy(ListHead* head) {
    ListHead* n = head->next.get();
    while (n != head) {
        // (a null link is read through, as on the PS3)
        auto* o = reinterpret_cast<SavedObj*>(reinterpret_cast<u8*>(n) - 4);
        n = n->next.get();
        if (o) o->vt->destroy(o);
    }
    n->prev = n;
    n->next = n;
}

}  // namespace gowc::game
