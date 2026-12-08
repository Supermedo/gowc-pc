// SuperMedo God of War Collection PC - decompiled GOW1: static initializers of package P00 (AI templates,
// decision trees, animation navigation banks, script entities: 0x10000-0x1b574).
#include <cstring>

#include "sdk/cxxrt.h"
#include "gow1//game/statics.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/level_system.h"
#include "gow1/engine/script_registry.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/game/c4_handle.h"
#include "gow1/mem/heap.h"
#include "gow1/game/decision_tree.h"
#include "gow1/foe/decision_tree.h"
#include "gow1/engine/script_vm.h"
#include "gow1/vfs/vfs.h"
#include "gow1/vfs/tweak_template.h"

// not decompiled yet
namespace gowc::render { struct TextureSet; void texture_set_visit(TextureSet*, void*); }   // 0x187c4 (empty) default_shader.cpp
namespace gowc::game { const char* global_data_name(); }   // 0x34d8a0 (B)
namespace gowc::game { const char* level_data_name(); }   // 0x34d8a8 (B)
namespace gowc::game { const char* entity_vars_name(); }   // 0x34d8b0 (B)
namespace gowc::game { const char* internal3_vars_name(); }   // 0x34d8b8 (B)
namespace gowc::game { void entity_anim_done(void* o, gowc::u8* p); }   // 0x34dfb0 (B)
extern "C" {
extern gowc::u8 g_0052bbc0[0x2c];        // +0x28: the Internal3 table's default (f32, negated)
// script entity classes (engine): registered by name, the factory is called when a level names the class


}

namespace gowc::game {
void script_level_changed(s32 slot, s32 arg);   // script_requests.cpp 0x2971c
void hero_vars_read(engine::ScriptVarTable*, u16 index, be<u32>* out);   // script_vars_b.cpp 0x1bd38
void hero_vars_write(engine::ScriptVarTable*, u16 index, u32 value);     // script_vars_b.cpp 0x1b958
void entity_vars_read(engine::ScriptVarTable*, u16 index, be<u32>* out); // script_misc_b.cpp 0x187b8

// =========================================================================================================
// soldier templates (0x10200-0x106ac)

mem::Pool* g_soldier_template_pool;   // @gow1 00535130

// @gow1 00010644
static mem::Pool* soldier_template_no_pool() { return nullptr; }

// @gow1 0001064c @gow1 0001069c
void soldier_template_static_init() { g_soldier_template_pool = soldier_template_no_pool(); }

// =========================================================================================================
// decision tree templates (0x106ac-0x11d00): one list object with a vtable

struct TemplateList;
struct TemplateListVt {
    void (*slot_00)();   // 0x00
    void (*slot_04)();   // 0x04
    void (*slot_08)();   // 0x08
    void (*slot_0c)();   // 0x0c
};
struct TemplateList {
    bep<const TemplateListVt> vt;   // +0x00
    ListHead templates;             // +0x04
};
GOWC_SIZE(TemplateList, 0x0c);

extern const TemplateListVt g_template_list_vt;
extern const TemplateListVt g_template_list_base_vt;

namespace {
// @gow1 0034d018 @gow1 00361464  (destructor) the base table put back
void template_list_destruct(TemplateList* t) { t->vt = &g_template_list_base_vt; }

// @gow1 0034cfcc @gow1 00361418  destructed, its 12 bytes back to the vfs pool of that size
void template_list_destroy(TemplateList* t) {
    t->vt = &g_template_list_base_vt;
    mem::pool_free(vfs::pool_for(0xc), t);
}

// @gow1 0034cf48  slot 0x08: an instance's value let go (nothing here)
void template_list_release(TemplateList*, u32) {}

// @gow1 0034cf4c  slot 0x0c: an instance directory going away: its value (+0x28) let go through slot 0x08
void template_list_dir_gone(TemplateList* t, vfs::InstanceDir* d) {
    using Release = void (*)(TemplateList*, u32);
    reinterpret_cast<Release>(t->vt->slot_08)(t, u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(d) + 0x28)));
}

using TVFn = void (*)();
}  // namespace

const TemplateListVt g_template_list_vt = {   // @gow1 004d0e40
    reinterpret_cast<TVFn>(template_list_destruct), reinterpret_cast<TVFn>(template_list_destroy),
    reinterpret_cast<TVFn>(template_list_release), reinterpret_cast<TVFn>(template_list_dir_gone),
};
const TemplateListVt g_template_list_base_vt = {   // (the vfs base template table 0x4d0e58, as this list sees it)
    reinterpret_cast<TVFn>(vfs::template_base_destruct), reinterpret_cast<TVFn>(vfs::template_base_destroy),
    gowc::sdk::pure_virtual_called, gowc::vfs::template_slot_nothing,
};

TemplateList g_decision_tree_templates;   // @gow1 00535138

// @gow1 00011c80 @gow1 00011cf0
void decision_tree_static_init() {
    g_decision_tree_templates.vt = &g_template_list_vt;
    init(&g_decision_tree_templates.templates);
}

// destroy path of 0x11c80: the derived destructor is empty, the base one only resets the vtable
// @gow1 00011ce0
void decision_tree_static_term() { g_decision_tree_templates.vt = &g_template_list_base_vt; }

// =========================================================================================================
// animation navigation banks (0x11d00-0x11ebc)

// 0x535148 is the creature AI table pool, g_creature_ai_pool (creature_ai.cpp); s53: this file had a second
// port variable for the same PS3 word, so the tables were freed into a null pool
extern bep<mem::Pool> g_creature_ai_pool;   // 0x535148 creature_ai.cpp

// @gow1 00011d00
static mem::Pool* anim_navigation_no_pool() { return nullptr; }

// @gow1 00011e5c @gow1 00011eac
void anim_navigation_static_init() { g_creature_ai_pool = anim_navigation_no_pool(); }

// =========================================================================================================
// the AI function table (0x11ebc-0x14430)
// 28 functions the AI scripts can call, each with a name (empty in this build), the function, an optional
// table of named values for its argument and a kind (0..3). The named-value table has four entries.

using AiFunction = void();
struct AiNamedValue {
    bep<const char> name;   // +0x00
    be<u16> value;          // +0x04 a halfword (0x14134 stores it with sth)
    u8 _06[2];
};
struct AiFunctionEntry {
    bep<const char> name;               // +0x00
    bfn<AiFunction> function;           // +0x04
    bep<AiNamedValue> values;           // +0x08 argument names, or null
    be<u16> kind;                       // +0x0c 0..3, a halfword (0x13850 reads it with lhz)
    u8 _0e[2];
};
GOWC_SIZE(AiFunctionEntry, 0x10);

struct AiFunctionTable {
    AiFunctionEntry functions[28];      // 0x535150
    bep<mem::Pool> pools[3];            // 0x535310
    AiNamedValue values[4];             // 0x53531c
};
GOWC_OFFSET(AiFunctionTable, pools, 0x1c0);
GOWC_OFFSET(AiFunctionTable, values, 0x1cc);
GOWC_SIZE(AiFunctionTable, 0x1ec);
AiFunctionTable g_ai_functions;   // @gow1 00535150 @gow2-twin 00570330

// the empty name every entry starts with (a string literal at 0x47bb60)
static const char kNoName[] = "";

// @gow1 00013820 @gow2-twin 00012450 @gow2-twin 000124d8
static mem::Pool* ai_functions_no_pool_2() { return nullptr; }
// @gow1 00013828
static mem::Pool* ai_functions_no_pool_1() { return nullptr; }
// @gow1 00013830
static mem::Pool* ai_functions_no_pool_0() { return nullptr; }

// @gow1 00014134 @gow1 00014420 @gow2-open 00013474
void ai_functions_static_init() {
    struct Init {
        AiFunction* function;
        bool with_values;
        u32 kind;
    };
    // the functions are (foe/decision_tree.cpp); stored as AiFunction, the walk casts back
    auto f = [](foe::AiCondition* c) { return reinterpret_cast<AiFunction*>(c); };
    const Init kInit[28] = {
        {f(foe::ai_foe_azimuth), false, 0}, {f(foe::ai_foe_bearing), false, 0},
        {f(foe::ai_foe_distance), false, 0}, {f(foe::ai_group_poke), false, 1},
        {f(foe::ai_self_motion), true, 2}, {f(foe::ai_foe_motion), true, 2},
        {f(foe::ai_group_poke), false, 1}, {f(foe::ai_foe_in_front), false, 1},
        {f(foe::ai_foe_on_side), false, 1}, {f(foe::ai_self_meter), false, 0},
        {f(foe::ai_foe_meter), false, 0}, {f(foe::ai_foe_move_kind1), false, 1},
        {f(foe::ai_foe_above), false, 1}, {f(foe::ai_foe_side), false, 0},
        {f(foe::ai_foe_ahead), false, 0}, {f(foe::ai_foe_height), false, 0},
        {f(foe::ai_foe_on_top), false, 1}, {f(foe::ai_foe_still), false, 1},
        {f(foe::ai_foe_attacking), false, 1}, {f(foe::ai_foe_flat_distance), false, 0},
        {f(foe::ai_self_bearing_from_foe), false, 0}, {f(foe::ai_self_state), false, 1},
        {f(foe::ai_self_room), false, 1}, {f(foe::ai_foe_move_id), false, 3},
        {f(foe::ai_group_free), false, 1}, {f(foe::ai_spawner_ready), false, 1},
        {f(foe::ai_player_word88), false, 3}, {f(foe::ai_player_half66), false, 3},
    };
    AiFunctionTable& t = g_ai_functions;
    for (int i = 0; i < 4; ++i) {
        t.values[i].name = kNoName;
        t.values[i].value = u16(i);
    }
    for (int i = 0; i < 28; ++i) {
        t.functions[i].name = kNoName;
        t.functions[i].function = kInit[i].function;
        t.functions[i].values = kInit[i].with_values ? t.values : nullptr;
        t.functions[i].kind = u16(kInit[i].kind);
    }
    t.pools[2] = ai_functions_no_pool_2();
    t.pools[1] = ai_functions_no_pool_1();
    t.pools[0] = ai_functions_no_pool_0();
}

// =========================================================================================================
// script entities (0x14430-0x1b574): the script variable tables and entity lists

// script_vars.cpp
void global_data_read(engine::ScriptVarTable*, u16 index, be<u32>* out);   // 0x185dc
void global_data_write(engine::ScriptVarTable*, u16 index, u32 value);     // 0x1af10
void level_data_read(engine::ScriptVarTable*, u16 index, be<u32>* out);    // 0x186b4
void level_data_write(engine::ScriptVarTable*, u16 index, u32 value);      // 0x1bd04
void var_table_no_call(engine::ScriptVarTable*, u16, be<u32>*, be<u32>*);  // 0x34d880
void internal3_call(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack);
void entity_vars_call(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack);   // script_start.cpp 0x1efb8   // script_internal3.cpp 0x29974

const ScriptVarTableVt g_global_data_vt = {   // @gow1 004d0ff8
    reinterpret_cast<void (*)()>(gowc::game::global_data_name), reinterpret_cast<void (*)()>(global_data_read), reinterpret_cast<void (*)()>(global_data_write),
    reinterpret_cast<void (*)()>(var_table_no_call),
};
const ScriptVarTableVt g_level_data_vt = {   // @gow1 004d0fe0
    reinterpret_cast<void (*)()>(gowc::game::level_data_name), reinterpret_cast<void (*)()>(level_data_read), reinterpret_cast<void (*)()>(level_data_write),
    reinterpret_cast<void (*)()>(var_table_no_call),
};
const ScriptVarTableVt g_entity_vars_vt = {   // @gow1 004d0fc8
    reinterpret_cast<void (*)()>(gowc::game::entity_vars_name), reinterpret_cast<void (*)()>(entity_vars_read), reinterpret_cast<void (*)()>(render::texture_set_visit), reinterpret_cast<void (*)()>(entity_vars_call),
};
const ScriptVarTableVt g_internal3_vars_vt = {   // @gow1 004d0fb0
    reinterpret_cast<void (*)()>(gowc::game::internal3_vars_name), reinterpret_cast<void (*)()>(hero_vars_read), reinterpret_cast<void (*)()>(hero_vars_write), reinterpret_cast<void (*)()>(internal3_call),
};

const EntityListOwnerVt g_entity_list_owner_vt = {   // @gow1 004d12d0
    reinterpret_cast<void (*)()>(gowc::game::entity_anim_done),
};

ScriptVariables g_script_variables;   // @gow1 00535340 @gow2-twin 00570588

namespace {

// @gow1 001acde0 @gow2-twin 002a198c  a variable table into the first free of the 16 slots at 0x6cf90c, once
void table_register(void* table) {
    for (auto& slot : engine::g_script_tables.tables)
        if (slot.get() == table) return;
    for (auto& slot : engine::g_script_tables.tables)
        if (!slot) {
            slot = static_cast<engine::ScriptVarTable*>(table);
            return;
        }
}

u8* script_vars() { return reinterpret_cast<u8*>(&g_script_variables); }
be<u32>& u32_at(u32 off) { return *reinterpret_cast<be<u32>*>(script_vars() + off); }
be<u16>& u16_at(u32 off) { return *reinterpret_cast<be<u16>*>(script_vars() + off); }

}  // namespace

// @gow1 0001899c  the AI function count (+0x38) and its 100 slots (+0x3c)
void script_ai_functions_reset() {
    for (u32 i = 0; i < 100; ++i) u32_at(0x3c + 4 * i) = 0;
    u16_at(0x38) = 0;
}

// @gow1 0001934c  the Internal3 variables
void script_internal3_reset() {
    table_register(&g_script_variables.internal3_vt);
    u32_at(0x4150) = 0;
    const f32 d = *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28);
    *reinterpret_cast<be<f32>*>(script_vars() + 0x4154) = -d;
}

// @gow1 00019398  the Entity variables
void script_entity_vars_reset() {
    table_register(&g_script_variables.entity_vt);
    for (u32 off = 0x4134; off <= 0x4148; off += 4) u32_at(off) = 0;
}

// @gow1 000193ec  the LevelData variables: 0x500 pairs of words
void script_level_data_reset() {
    table_register(&g_script_variables.level_data_vt);
    u32_at(0x412c) = 0;
    for (u32 i = 0; i < 0x500; ++i) {
        u32_at(0x192c + 8 * i) = 0;
        u32_at(0x1930 + 8 * i) = 0;
    }
}

// @gow1 00019464  the GlobalData variables: 0x400 ids (-1), 0x80 entries of 0x1c, a 0x100-byte block
void script_global_data_reset() {
    table_register(&g_script_variables.global_data_vt);
    for (u32 i = 0; i < 0x400; ++i) u16_at(0x218 + 2 * i) = 0xffff;
    for (u32 i = 0; i < 0x80; ++i) {
        u8* e = script_vars() + 0xa18 + 0x1c * i;
        e[8] = 0;
        e[0x19] = 0;
        *reinterpret_cast<be<u32>*>(e) = 0;
        *reinterpret_cast<be<u32>*>(e + 4) = 0;
        e[0x18] = 0;
    }
    std::memset(script_vars() + 0x1818, 0, 0x100);
    u32_at(0x1920) = 0;
    u32_at(0x1918) = 0;
    u32_at(0x191c) = 0;
}

ScriptEntityLists g_script_entity_lists;   // @gow1 0053949c

// @gow1 00015a60
void script_counters_reset() {
    for (auto& w : g_script_variables.countdown) w = 0.0f;
    for (auto& w : g_script_variables.countdown_total) w = 0.0f;
    for (auto& b : g_script_variables.countdown_flags) b = 0;
}

namespace {
mem::Pool* make_pool(u32 size, u32 count, u32 grow) {
    return mem::pool_create(mem::heap_current(), size, count, grow, 8);
}
}  // namespace

// @gow1 0002ac04  the script entity system: its class-4 handle (0x2645c each frame), the entity pools and
// the SCR_Entities script type
void script_entities_init() {
    c4_handle_spawn(0x1000, reinterpret_cast<void*>(script_entities_frame));
    ScriptEntityLists& l = g_script_entity_lists;
    // in the order the PS3 code makes them
    l.pools[2] = mem::pool_create(mem::heap_current(), 0xa8, 0x20, 0x20, 0x10);
    l.pools[1] = make_pool(0x1c, 0x10, 0x10);
    l.pool_c4 = make_pool(0x0c, 0x10, 0x10);
    l.pools[13] = make_pool(0x10, 0x20, 0x20);
    l.pool_64 = make_pool(0x1c, 4, 4);
    l.pools[12] = make_pool(0x14, 0x20, 0x20);
    l.pool_c8 = make_pool(0x0c, 0x10, 0x10);
    l.pools[0] = make_pool(0x40, 0x10, 0x10);
    l.pools[11] = make_pool(0x34, 0x20, 0x20);
    l.pools[10] = make_pool(0x40, 0x20, 0x20);
    l.pools[9] = make_pool(0x28, 0x20, 0x20);
    l.pools[8] = make_pool(0x18, 0x20, 0x20);
    l.pools[7] = make_pool(0x18, 0x20, 0x20);
    l.pools[6] = make_pool(0x10, 0x20, 0x20);
    l.pools[5] = make_pool(0x24, 0x10, 0x10);
    l.pools[4] = make_pool(0x20, 0x10, 0x10);
    l.pools[3] = make_pool(0x1c, 0x10, 0x10);
    engine::frame_register(engine::current_frame(), "SCR_Entities", bfn<void(engine::C4Obj*)>::to_addr(scr_entities_run));
    l.movie_stage = 0;
    g_script_variables.movie_waiting = 0;
    g_script_variables.movie_kind = 0;
    g_script_variables.movie_name[0] = 0;
    l.movie_flags = 0;
    l._e0 = 0;
    l.movie_request = 0;
    g_level_system.on_level = script_level_changed;
    script_counters_reset();
}

// script_entities_setup (0x34d8c4): moved to src/engine/game/script_entity_shared.cpp (GOW2 uses it)
void script_entities_setup();

// @gow1 0001b41c @gow1 0001b564 @gow2-open 0001ae58
void script_entities_static_init() {
    ScriptEntityLists& l = g_script_entity_lists;
    init(&l.owner_list);
    l.owner_vt = &g_entity_list_owner_vt;
    init(&l.list_539528);
    init(&l.list_539530);
    init(&l.list_5394f8);
    init(&l.gone_levels);
    init(&l.calls);
    init(&l.gone_defs);
    g_script_variables.global_data_vt = &g_global_data_vt;
    g_script_variables.level_data_vt = &g_level_data_vt;
    g_script_variables.entity_vt = &g_entity_vars_vt;
    g_script_variables.internal3_vt = &g_internal3_vars_vt;
    init(&l.list_539518);
    init(&l.list_539520);
    init(&g_script_variables.timers);
    ::gowc::engine::register_script_type("SCR_Entities", script_entities_setup);
}


// ---- the decision trees (the AI pools 0..2 made on first use)
namespace {
void* ai_pool_alloc(u32 i, u32 size) {
    bep<mem::Pool>& pool = g_ai_functions.pools[i];
    if (!pool) pool = vfs::pool_for(size);
    return mem::pool_alloc(pool.get());
}
// @gow1 00013dbc
DtNode* dt_node_alloc() { return static_cast<DtNode*>(ai_pool_alloc(0, sizeof(DtNode))); }
// @gow1 00013bb0
void dt_node_free(DtNode* n) { mem::pool_free(g_ai_functions.pools[0].get(), n); }

// @gow1 00013be0  every node freed, last first (a script node's object destroyed), the ring emptied
void decision_tree_clear(DecisionTree* t) {
    auto* head = reinterpret_cast<DtNode*>(&t->next);
    s32 n = 0;
    for (DtNode* p = t->next.get(); p != head; p = p->next.get()) ++n;
    for (s32 i = n - 1; i >= 0; --i) {
        DtNode* node = t->next.get();
        for (s32 k = 0; k < i && node != head; ++k) node = node->next.get();
        if (node->kind == 1 && u32(node->a)) {
            // the node's DtScript (made in decision_tree_load) destroyed through its vtable slot 1. s54: the
            // port's DtScriptVt holds native pointers; reading it as 4-byte PS3 words took the high half of
            // the dtor's pointer (0) and the level unload called null.
            auto* sc = ptr<DtScript>(u32(node->a));
            sc->vt->destroy(sc);
        }
        dt_node_free(node);
    }
    t->prev = head;
    t->next = head;
}

void decision_tree_destroy(DecisionTree* t);
const DecisionTreeVt g_decision_tree_vt = {decision_tree_destruct, decision_tree_destroy};   // @gow1 004d0fa0
// @gow1 00013cfc
void decision_tree_destroy(DecisionTree* t) {
    t->vt = &g_decision_tree_vt;
    decision_tree_clear(t);
    mem::free_checked(t);
}

// (as vfs 0x34d7d8)
s32 dt_var_get_int(vfs::Var*) { return 0; }
// (as vfs 0x34d7e0)
void dt_var_set_number(vfs::Var*, double) {}
// (as vfs 0x34d7e4)
void dt_var_set_int(vfs::Var*, s32) {}
// @gow1 0034d7e8
void dt_var_set_value(vfs::Var* v, void* value) { v->value = value; }
// (as vfs 0x34d7d0)
double dt_var_number(vfs::Var*) { return 0; }
// (as vfs 0x1c258c / 0x34d04c)
void dt_var_nothing() {}
s32 dt_var_zero(vfs::Var*) { return 0; }
// @gow1 00013d8c
void decision_tree_var_free(void* p) { mem::pool_free(g_ai_functions.pools[2].get(), p); }
// @gow1 0034d7f0
void dt_var_dtor(vfs::Object* o) { vfs::object_destruct(o); }
// @gow1 0034d82c
void dt_var_destroy(vfs::Object* o) {
    vfs::object_destruct(o);
    decision_tree_var_free(o);
}
template <class F>
void (*vslot(F* f))() { return reinterpret_cast<void (*)()>(f); }

// the stream's little-endian halves / words (a written stream gets them the same way round)
void io16(vfs::Stream* st, u16& v) {
    u8 b[2] = {u8(v), u8(v >> 8)};
    st->vt->read(st, b, 2);
    v = u16(b[0] | (b[1] << 8));
}
void io32(vfs::Stream* st, u32& v) {
    u8 b[4] = {u8(v), u8(v >> 8), u8(v >> 16), u8(v >> 24)};
    st->vt->read(st, b, 4);
    v = u32(b[0]) | (u32(b[1]) << 8) | (u32(b[2]) << 16) | (u32(b[3]) << 24);
}
// a number node's values: b as two halves, c, then a as two halves
void io_number_node(vfs::Stream* st, u32& a, u32& b, u32& c) {
    u16 bh = u16(b >> 16), bl = u16(b);
    io16(st, bh);
    io16(st, bl);
    b = (u32(bh) << 16) | bl;
    io32(st, c);
    u16 ah = u16(a >> 16), al = u16(a);
    io16(st, ah);
    io16(st, al);
    a = (u32(ah) << 16) | al;
}

// @gow1 00014bb0  slot 0x34: the tree from (or to) the stream: an optional '#' (the newer format), the
// node count (u32), then per node its kind byte and a number node's three values or a script object
void dt_var_load(vfs::Var* v, vfs::Stream* st, u32) {
    auto* t = static_cast<DecisionTree*>(v->value.get());
    auto* head = reinterpret_cast<DtNode*>(&t->next);
    u8 marker = '#';
    u32 count = 0;
    for (DtNode* p = t->next.get(); p != head; p = p->next.get()) ++count;
    const bool writing = u32(st->writing) != 0;
    if (writing || (marker = st->vt->peek(st)) == '#') st->vt->read(st, &marker, 1);
    io32(st, count);
    if (!writing) decision_tree_clear(t);
    for (u32 i = 0; i < count; ++i) {
        if (!writing) {
            DtNode* n = dt_node_alloc();
            n->prev = nullptr;
            n->next = nullptr;
            u8 kind;
            st->vt->read(st, &kind, 1);
            if (kind == 0) {
                u32 a = 0, b = 0, c = 0;
                io_number_node(st, a, b, c);
                n->kind = 0;
                n->a = a;
                n->b = b;
                n->c = c;
            } else if (kind == 1) {
                DtScript* sc = dt_script_alloc();
                dt_script_construct(sc);
                dt_script_load(sc, st, marker == '#' ? 1 : 0);
                n->kind = 1;
                n->a = addr_of(sc);
            }
            DtNode* tail = t->prev.get();
            n->next = head;
            t->prev = n;
            n->prev = tail;
            tail->next = n;
        } else {
            DtNode* n = t->next.get();
            for (u32 k = 0; k < i && n != head; ++k) n = n->next.get();
            u8 kind = n->kind;
            st->vt->read(st, &kind, 1);
            if (kind == 0) {
                u32 a = n->a, b = n->b, c = n->c;
                io_number_node(st, a, b, c);
            } else if (kind == 1) {
                dt_script_load(ptr<DtScript>(u32(n->a)), st, 1);
            }
        }
    }
}
}  // namespace

// @gow1 00013838 @gow1 000147e4
void decision_tree_construct(DecisionTree* t) {
    t->vt = &g_decision_tree_vt;
    auto* head = reinterpret_cast<DtNode*>(&t->next);
    t->prev = head;
    t->next = head;
}
// @gow1 00013d3c @gow1 00013d4c
void decision_tree_destruct(DecisionTree* t) {
    t->vt = &g_decision_tree_vt;
    decision_tree_clear(t);
}
// @gow1 00013e38
void* dtre_instance_alloc() { return ai_pool_alloc(1, 0x24); }
// @gow1 00013d5c
void dtre_instance_free(void* p) { mem::pool_free(g_ai_functions.pools[1].get(), p); }
// @gow1 00013eb4
vfs::Var* decision_tree_var_alloc() { return static_cast<vfs::Var*>(ai_pool_alloc(2, sizeof(vfs::Var))); }
// @gow1 00013bac @gow2-twin 000108a8
void decision_tree_changed(vfs::Var*) {}

const vfs::VarVt g_decision_tree_var_vt = {vslot(dt_var_dtor), vslot(dt_var_destroy), vfs::object_set_name,
    vfs::object_set_hash, dt_var_nothing, dt_var_number, vslot(dt_var_get_int), vslot(dt_var_zero),
    vslot(dt_var_set_number), vslot(dt_var_set_int), dt_var_nothing, dt_var_nothing, vslot(dt_var_set_value),
    vslot(dt_var_load)};   // @gow1 004d0f60

}  // namespace gowc::game
