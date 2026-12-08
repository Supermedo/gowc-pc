// SuperMedo God of War Collection PC - decompiled GOW2: the script variables' resets and the level script
// handlers' list (GOW1 game/game_systems.cpp handlers_init 0x1ac58 / handler_list_reset 0x1ac04 and the resets
// in game/ai_scripts.cpp). GOW2's script variables are not one block as in GOW1 (0x535340): each variable table
// (a 4-byte vtable word, then its data) is its own global, and several tables grew.
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "gow1/engine/script_vm.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/script_handlers.h"
#include "gow1/mem/heap.h"

extern "C" {
// the variable tables (their vtables are set by the SCR_Entities static init, unit_inits.cpp)
extern gowc::u8 g_005708f0[0x188c];   // GlobalData: 0x400 ids, 0x96 entries of 0x1c, flags, three words
extern gowc::u8 g_0057217c[0x3008];   // LevelData: 0x600 pairs of words, then a word (+0x3004)
extern gowc::u8 g_00575184[0x10];     // Internal3: +4 a word, +8 a float
extern gowc::u8 g_005751c0[0x8c];     // Entity: 15 words from +4
extern gowc::u8 g_0058c6d0[0x4e4];    // 0x32 slots of 0x14 from +4; 2 records of 0x7c at +0x3ec
extern gowc::u8 g_0056bc90[0x30];     // a constants block (+0x28 the float Internal3 starts from, negated)
extern gowc::be<gowc::u16> g_0057070e;           // the AI function count
extern gowc::be<gowc::u32> g_00570710[100];      // the AI functions
extern gowc::be<gowc::u32> g_005708e8;           // (GOW1 g_script_entity_lists.now)
extern gowc::be<gowc::f32> g_00575268, g_0057526c;   // (GOW1 .time, .restart_time)
extern gowc::be<gowc::u32> g_005708a0;           // the handler count
extern gowc::be<gowc::u32> g_005708a4[32];       // the handlers (their native make functions, by record type)
extern gowc::be<gowc::s32> g_00543398, g_0054339c, g_005433a0;   // the indices of three handlers
extern gowc::u8 g_0051a358[8], g_0051a378[8], g_0051a370[8];       // those three handlers' OPDs
extern gowc::be<gowc::u32> g_005753e0;          // the group list (GOW1 0x539640)
extern gowc::u8 g_0058cabc[];   // (not 16-aligned: no size) the visited records (0x7c bytes each; GOW1 g_visited_records)
extern gowc::be<gowc::u32> g_005752bc;    // the handlers' name strings (a type byte and a name each)
extern gowc::be<gowc::s32> g_00575180;    // the next free LevelData index (GOW1 .level_next)
extern gowc::u8 g_0051a348[8], g_0051a340[8], g_0051a338[8], g_0051a330[8], g_00519e60[8], g_0051a398[8],
    g_0051a390[8], g_0051a388[8], g_0051a380[8], g_0051a368[8], g_0051a360[8], g_0051a350[8];
}

namespace gowc::game {

namespace {
using be32 = be<u32>;
be32& w(u8* b, u32 off) { return *reinterpret_cast<be32*>(b + off); }
be<u16>& h(u8* b, u32 off) { return *reinterpret_cast<be<u16>*>(b + off); }

// @gow2 002a198c  GOW1 table_register 0x1acde0: a variable table into the first free of the 16 slots, once
void table_register(void* table) {
    for (auto& slot : engine::g_script_tables.tables)
        if (slot.get() == table) return;
    for (auto& slot : engine::g_script_tables.tables)
        if (!slot) {
            slot = static_cast<engine::ScriptVarTable*>(table);
            return;
        }
}
}  // namespace

// @gow2 00017c18  GOW1 script_ai_functions_reset 0x1899c
void script_ai_functions_reset2() {
    for (auto& f : g_00570710) f = 0;
    g_0057070e = 0;
}

// @gow2 000f3e8c  (new) 0x32 slots, then two records' words and ids
void script_slots_reset2() {
    u8* b = g_0058c6d0;
    w(b, 0) = 0;
    for (u32 i = 0; i < 0x32; ++i) {
        u8* e = b + 4 + 0x14 * i;
        w(e, 4) = 0xffffffffu;
        w(e, 0) = 0;
        w(e, 0x10) = 0;
        w(e, 0xc) = 0;
        w(e, 8) = 0;
    }
    for (u32 r = 0; r < 2; ++r) {
        u8* e = b + 0x3ec + 0x7c * r;
        for (u32 off = 0; off < 0x20; off += 4) w(e, off) = 0;
        w(e, 0x78) = 0;
        h(e, 0x70) = 0xffff;
        h(e, 0x72) = 0;
        w(e, 0x74) = 0;
    }
}

// @gow2 00018910  GOW1 script_entity_vars_reset 0x19398 (15 words here, 6 in GOW1)
void script_entity_vars_reset2() {
    table_register(g_005751c0);
    for (u32 off = 4; off < 0x40; off += 4) w(g_005751c0, off) = 0;
}

// @gow2 000188c4  GOW1 script_internal3_reset 0x1934c
void script_internal3_reset2() {
    table_register(g_00575184);
    w(g_00575184, 4) = 0;
    *reinterpret_cast<be<f32>*>(g_00575184 + 8) = -f32(*reinterpret_cast<be<f32>*>(g_0056bc90 + 0x28));
}

// @gow2 000189fc  GOW1 script_global_data_reset 0x19464 (0x96 entries; 16 flag bytes, not a 0x100-byte block)
void script_global_data_reset2() {
    u8* b = g_005708f0;
    table_register(b);
    for (u32 i = 0; i < 0x400; ++i) h(b, 4 + 2 * i) = 0xffff;
    for (u32 i = 0; i < 0x96; ++i) {
        u8* e = b + 0x804 + 0x1c * i;
        e[8] = 0;
        e[0x19] = 0;
        w(e, 0) = 0;
        w(e, 4) = 0;
        e[0x18] = 0;
    }
    w(b, 0x1884) = 0;
    w(b, 0x187c) = 0;
    w(b, 0x1880) = 0;
    for (u32 off = 0x186c; off <= 0x187b; ++off) b[off] = 0;
}

// @gow2 00018984  GOW1 script_level_data_reset 0x193ec (0x600 pairs here)
void script_level_data_reset2() {
    u8* b = g_0057217c;
    table_register(b);
    w(b, 0x3004) = 0;
    for (u32 i = 0; i < 0x600; ++i) {
        w(b, 4 + 8 * i) = 0;
        w(b, 8 + 8 * i) = 0;
    }
}

// @gow2 00019ff8  GOW1 handler_list_reset 0x1ac04
void handler_list_reset2() {
    g_005708e8 = 0;
    g_0057526c = 0.0f;
    g_00575268 = 0.0f;
    script_ai_functions_reset2();
    script_slots_reset2();
    script_entity_vars_reset2();
    script_internal3_reset2();
    script_global_data_reset2();
    script_level_data_reset2();
}

namespace {
// @gow2 00014e98  GOW1 handler_add 0x15aa0: three handlers' indices kept
void handler_add2(u8* opd, void (*make)()) {
    if (opd == g_0051a358) g_00543398 = s32(u32(g_005708a0));
    if (opd == g_0051a378) g_0054339c = s32(u32(g_005708a0));
    if (opd == g_0051a370) g_005433a0 = s32(u32(g_005708a0));
    g_005708a4[u32(g_005708a0)] = bfn<void()>::to_addr(make);
    g_005708a0 = u32(g_005708a0) + 1;
}
}  // namespace

// @gow2 0001a084  GOW1 handlers_init 0x1ac58 (15 handlers)
struct LevelScriptObj;
// the handlers' make functions (script_handlers2.cpp; the table keeps these native functions, not the OPDs)
LevelScriptObj* level_script_make_511060();
LevelScriptObj* level_script_make_511088();
LevelScriptObj* level_script_make_5110b0();
LevelScriptObj* level_script_make_5110d8();
LevelScriptObj* level_script_make_511100();
LevelScriptObj* level_script_make_511128();
LevelScriptObj* level_script_make_511150();
LevelScriptObj* level_script_make_511178();
LevelScriptObj* level_script_make_5111a0();
LevelScriptObj* level_script_make_5111c8();
LevelScriptObj* level_script_make_5111f0();
LevelScriptObj* level_script_make_511218();
LevelScriptObj* level_script_make_511240();
LevelScriptObj* level_script_make_511268();
LevelScriptObj* level_script_make_511290();

void handlers_init2() {
    handler_list_reset2();
    const struct { u8* opd; void (*make)(); } list[] = {
        {g_0051a348, reinterpret_cast<void (*)()>(level_script_make_511290)},
        {g_0051a340, reinterpret_cast<void (*)()>(level_script_make_511268)},
        {g_0051a338, reinterpret_cast<void (*)()>(level_script_make_511240)},
        {g_0051a330, reinterpret_cast<void (*)()>(level_script_make_511218)},
        {g_00519e60, reinterpret_cast<void (*)()>(level_script_make_5111f0)},
        {g_0051a398, reinterpret_cast<void (*)()>(level_script_make_5111c8)},
        {g_0051a390, reinterpret_cast<void (*)()>(level_script_make_5111a0)},
        {g_0051a388, reinterpret_cast<void (*)()>(level_script_make_511178)},
        {g_0051a380, reinterpret_cast<void (*)()>(level_script_make_511150)},
        {g_0051a378, reinterpret_cast<void (*)()>(level_script_make_511128)},
        {g_0051a370, reinterpret_cast<void (*)()>(level_script_make_511100)},
        {g_0051a368, reinterpret_cast<void (*)()>(level_script_make_5110d8)},
        {g_0051a360, reinterpret_cast<void (*)()>(level_script_make_5110b0)},
        {g_0051a358, reinterpret_cast<void (*)()>(level_script_make_511088)},
        {g_0051a350, reinterpret_cast<void (*)()>(level_script_make_511060)},
    };
    for (const auto& h : list) handler_add2(h.opd, h.make);
}

// the group list (0xc bytes; GOW1's is a 0x1c-byte vector): a word, then a ring {next, prev}
// @gow2 0002e04c @gow2 0002e03c
void group_list_construct2(u8* o) {
    u8* ring = o + 4;
    w(o, 8) = addr_of(ring);
    w(ring, 0) = addr_of(ring);
}

// @gow2 0002e0ac  GOW1 systems_2bbcc 0x2bbcc
void group_list_init2() {
    auto* o = static_cast<u8*>(mem::alloc(0xc));
    group_list_construct2(o);
    g_005753e0 = addr_of(o);
}

}  // namespace gowc::game

namespace gowc::game {
u32 record_mark_instance(VisitedRecord* r, engine::Instance* in);   // 0xf517c (src/gow1/game/behaviours.cpp)
void pending_add2(LevelScriptObj* o, s32 priority);                 // 0x19444 (script_handlers2.cpp)

namespace {
// GlobalData (g_005708f0): +4 the records' ids (s16 each, -1 none), +0x804 0x96 entries, +0x187c the next free id,
// +0x1880 the entry count, +0x1884 defaults being given
struct GlobalVar2 {
    be<u32> value;      // 0x00 (a string: its text slot << 4)
    be<u32> initial;    // 0x04
    char name[0x10];    // 0x08
    u8 type;            // 0x18
    u8 has_initial;     // 0x19
    u8 _1a[2];
};
GOWC_SIZE(GlobalVar2, 0x1c);
be<s16>* global_ids() { return reinterpret_cast<be<s16>*>(g_005708f0 + 4); }
GlobalVar2* globals() { return reinterpret_cast<GlobalVar2*>(g_005708f0 + 0x804); }
be<s32>& global_next() { return *reinterpret_cast<be<s32>*>(g_005708f0 + 0x187c); }
be<s32>& global_count() { return *reinterpret_cast<be<s32>*>(g_005708f0 + 0x1880); }
be<u32>& global_defaults() { return *reinterpret_cast<be<u32>*>(g_005708f0 + 0x1884); }
u8* record_at(LevelScriptObj* o) { return g_0058cabc + 0x7c * s32(s16(u16(o->record))); }
be<s32>& rw(u8* r, u32 off) { return *reinterpret_cast<be<s32>*>(r + off); }

u32 eval2(LevelScriptObj* o, ScriptParam& p, u32 kind) {
    if (s32(p.code) != -1) {
        script_eval_obj() = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}
// the declaring types' parameters after the base ones: the priority (+0xa0), then 16 initialisers (+0xa8)
ScriptParam& priority_param(LevelScriptObj* o) { return reinterpret_cast<ScriptParam*>(o + 1)[0]; }
void run_inits2(LevelScriptObj* o) {
    for (u32 i = 0; i < 16; ++i) eval2(o, reinterpret_cast<ScriptParam*>(o + 1)[1 + i], engine::kScriptNone);
}
template <typename Declare>
void declare_all2(LevelScriptObj* o, Declare declare) {
    const s32 first = s16(u16(o->rec_4a));
    const s32 count = s32(u16(o->rec_4c));
    const u32 strings = g_005752bc;
    if (!strings || count <= 0) return;
    auto* p = ptr<const u8>(strings);
    for (s32 i = 0; i < count; ++i) {
        const char* name = reinterpret_cast<const char*>(p + 1);
        declare(record_at(o), first + i, name, s8(p[0]));
        p = reinterpret_cast<const u8*>(name) + std::strlen(name) + 1;
    }
}
}  // namespace

// @gow2 00017720  GOW1 global_reserve 0x18538: a record's GlobalData ids reserved up to first + count (+0x10 its
// first, +0x14 its end)
void global_reserve2(u8* r, s32 first, s32 count) {
    if (s32(rw(r, 0x14)) == 0) rw(r, 0x10) = s32(global_next());
    if (first + count <= s32(rw(r, 0x14))) return;
    rw(r, 0x14) = first + count;
    global_next() = first + s32(rw(r, 0x10)) + count;
}

// @gow2 00018ae4  GOW1 level_reserve 0x19520: ... LevelData ones (+0x18 its first, +0x1c its end)
void level_reserve2(u8* r, s32 first, s32 count) {
    if (s32(rw(r, 0x1c)) == 0) rw(r, 0x18) = s32(g_00575180);
    if (first + count <= s32(rw(r, 0x1c))) return;
    rw(r, 0x1c) = first + count;
    g_00575180 = first + s32(rw(r, 0x18)) + count;
    if (s32(g_00575180) > 0x5ff) std::puts("Too many LevelData variables!");
}

// @gow2 00018d1c  GOW1 global_declare 0x1959c: a record's GlobalData id named: the entry of that name, else the
// first free one (a string one gets the next text slot)
void global_declare2(u8* r, s32 index, const char* name, s32 type) {
    be<s16>& slot = global_ids()[index + s32(rw(r, 0x10))];
    if (s16(slot) >= 0) return;
    u32 strings = 0;
    for (u32 i = 0;; ++i) {
        if (i >= 0x96) {   // (the PS3 goes on past the table, printing this for every entry)
            std::puts("Too many GlobalData variables!");
            return;
        }
        GlobalVar2& g = globals()[i];
        if (g.name[0] == 0) {
            std::strcpy(g.name, name);
            g.type = u8(type);
            if (u8(type) == engine::kScriptString) g.value = strings << 4;
            global_count() = s32(global_count()) + 1;
            slot = s16(i);
            return;
        }
        if (std::strcmp(g.name, name) == 0) {
            slot = s16(i);
            return;
        }
        if (g.type == engine::kScriptString) ++strings;
    }
}

// @gow2 00017838  GOW1 level_declare 0x18648: a record's LevelData index named
void level_declare2(u8* r, s32 index, const char* name, s32 type) {
    *reinterpret_cast<be<u32>*>(g_0057217c + 8 + 8 * (index + s32(rw(r, 0x18)))) = (addr_of(name) << 2) | (u32(type) & 3);
}

// @gow2 00017760  GOW1 global_defaults_set
void global_defaults_set2(u32 on) { global_defaults() = on; }

// @gow2 00019e74  GOW1 handler_instance_kept 0x1a964: the handler's instance kept in its record
u32 handler_instance_kept2(LevelScriptObj* o) {
    return record_mark_instance(reinterpret_cast<VisitedRecord*>(record_at(o)), o->instance.get());
}

// @gow2 0001d63c  GOW1 level_data_message 0x1db40: LevelData: 0 declared (waits for its level at priority + 1000);
// 1 its initialisers run
void level_data_message2(LevelScriptObj* o, void*, s32 what) {
    if (what == 0) {
        level_reserve2(record_at(o), s16(u16(o->rec_4a)), u16(o->rec_4c));
        declare_all2(o, level_declare2);
        pending_add2(o, s32(eval2(o, priority_param(o), engine::kScriptInt)) + 1000);
        return;
    }
    if (what == 1 && handler_instance_kept2(o) != 0) run_inits2(o);
}

// @gow2 0001d89c  GOW1 global_data_message 0x1dd90: GlobalData: the same, at its priority, the initialisers giving
// the defaults
void global_data_message2(LevelScriptObj* o, void*, s32 what) {
    if (what == 0) {
        global_reserve2(record_at(o), s16(u16(o->rec_4a)), u16(o->rec_4c));
        declare_all2(o, global_declare2);
        pending_add2(o, s32(eval2(o, priority_param(o), engine::kScriptInt)));
        return;
    }
    if (what == 1 && handler_instance_kept2(o) != 0) {
        global_defaults_set2(1);
        run_inits2(o);
        global_defaults_set2(0);
    }
}


// ---- the variable tables' slots (GOW2 vtables 0x511020 GlobalData, 0x511008 LevelData, 0x510ff0 Entity, 0x510fd8
// Internal3; native tables here, unit_inits.cpp points the tables' vtable words at them)

namespace {
// the running handler (GlobalData +0x1888, GOW2 0x572178) and its visited record
u8* running_record() {
    auto* run = ptr<LevelScriptObj>(u32(w(g_005708f0, 0x1888)));
    return g_0058cabc + 0x7c * s32(s16(u16(run->record)));
}
char* global_strings() { return reinterpret_cast<char*>(g_005708f0 + 0x186c); }   // (the PS3: 0x570588 + 0x1bd4)
}  // namespace

// @gow2 0001776c  GOW1 global_var 0x18564: the running handler's GlobalData variable `index`
GlobalVar2* global_var2(u32 index) {
    return &globals()[s16(global_ids()[index + u32(rw(running_record(), 0x10))])];
}

// @gow2 000177cc  GOW1 global_data_read 0x185dc (a string: its text)
void global_data_read2(engine::ScriptVarTable*, u16 index, be<u32>* out) {
    GlobalVar2* g = global_var2(index);
    if (g->type != engine::kScriptString) {
        *out = u32(g->value);
        return;
    }
    *out = addr_of(global_strings() + u32(g->value));
}

// @gow2 0001a4e0  GOW1 global_data_write 0x1af10: while defaults are given (the table's +0x1884) only the first write
// counts (and is kept as the default)
void global_data_write2(engine::ScriptVarTable* t, u16 index, u32 value) {
    GlobalVar2* g = global_var2(index);
    if (u32(w(reinterpret_cast<u8*>(t), 0x1884)) != 0) {
        if (g->has_initial) return;
        if (g->type != engine::kScriptString) g->initial = value;
        g->has_initial = 1;
    }
    if (g->type == engine::kScriptString) {
        if (value == 0) g->value = 0;
        else std::strncpy(global_strings() + u32(g->value), ptr<const char>(value), 0xf);   // @lib gow2 00372eec strncpy
        global_strings()[u32(g->value) + 0xf] = 0;
        return;
    }
    g->value = value;
}

// @gow2 00017868  GOW1 level_var 0x1863c: the running handler's LevelData word `index` (8-byte entries from +4)
be<u32>* level_var2(u32 index) {
    return reinterpret_cast<be<u32>*>(g_0057217c + 4 + 8 * (index + u32(rw(running_record(), 0x18))));
}
// @gow2 000178ac  GOW1 level_data_read 0x186b4
void level_data_read2(engine::ScriptVarTable*, u16 index, be<u32>* out) { *out = u32(*level_var2(index)); }
// @gow2 0001b684  GOW1 level_data_write 0x1bd04
void level_data_write2(engine::ScriptVarTable*, u16 index, u32 value) { *level_var2(index) = value; }

}  // namespace gowc::game

extern "C" {
}

namespace gowc::game {
const char* global_data_name();     // 0x39b578 (src/engine/game/script_entity_shared.cpp)
const char* level_data_name();      // 0x39b580
const char* entity_vars_name();     // 0x39b588
const char* internal3_vars_name();  // 0x39b590
void entity_vars_read(engine::ScriptVarTable*, u16, be<u32>* out);   // 0x17960
void internal3_vars_write2(engine::ScriptVarTable*, u16 index, u32 value);   // 0x1aef0 (hero_stats2.cpp)
void internal3_vars_read2(engine::ScriptVarTable*, u16 index, be<u32>* out);   // 0x1a66c (hero_stats2.cpp)
void internal3_call2(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack);   // 0x29ad8 (script_internal3_2.cpp)
void entity_vars_call2(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack);   // 0x1f040 (script_entity_call2.cpp)

// @gow2 0039b558  the tables' "no call" slot: an empty function
void var_table_nothing(engine::ScriptVarTable*, u16, be<u32>*, be<u32>*) {}
// @gow2 0001796c  the Entity table's write: an empty function
void var_table_no_write(engine::ScriptVarTable*, u16, u32) {}

// slot 0 gives the table's name (the vtable struct types it as taking the table)
#define N(f) reinterpret_cast<void (*)(engine::ScriptVarTable*)>(f)
// the GOW2 tables' vtables (native; the PS3 words at 0x511020 / 0x511008 / 0x510ff0 / 0x510fd8 are OPD addresses)
extern const engine::ScriptVarTableVt g_global_data_vt2 = {N(global_data_name), global_data_read2, global_data_write2,
                                                   var_table_nothing};
extern const engine::ScriptVarTableVt g_level_data_vt2 = {N(level_data_name), level_data_read2, level_data_write2,
                                                  var_table_nothing};
extern const engine::ScriptVarTableVt g_entity_vars_vt2 = {N(entity_vars_name), entity_vars_read, var_table_no_write,
                                                   entity_vars_call2};
extern const engine::ScriptVarTableVt g_internal3_vars_vt2 = {N(internal3_vars_name), internal3_vars_read2, internal3_vars_write2,
                                                      internal3_call2};
#undef N

u32 script_group_list2(s32 i);

}  // namespace gowc::game

// @gow2 000f3fd4 (GOW1 script_group_list 0xdb704)  the i-th list of script groups in use (null past the end): the two
// visited records' list 0 (+0x20) while their level (+0x78) is in, then the game's own (0x575260)
extern "C" gowc::u8 g_0057524c[0x5c];   // +0x14 the game's own group list
gowc::u32 gowc::game::script_group_list2(gowc::s32 i) {
    using namespace gowc;
    u8* const r0 = g_0058cabc;
    u8* const r1 = g_0058cabc + 0x7c;
    s32 n = 0;
    if (u32(*ptr<be<u32>>(addr_of(r0 + 0x78)))) {
        if (i == 0) return addr_of(r0 + 0x20);
        n = 1;
    }
    if (u32(*ptr<be<u32>>(addr_of(r1 + 0x78)))) {
        if (i == n) return addr_of(r1 + 0x20);
        ++n;
    }
    return i == n ? addr_of(g_0057524c + 0x14) : 0;
}
