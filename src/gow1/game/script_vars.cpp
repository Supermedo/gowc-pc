// SuperMedo God of War Collection PC - decompiled GOW1: the GlobalData and LevelData script variables
// (0x18538-0x186b4, 0x19520, 0x1959c, 0x1af10, 0x1bd04) and the two level script types that declare them
// (0x1db40 LevelData, 0x1dd90 GlobalData).
//
// A declaring object names `count` variables (its _4a) from index `first` (its _48) of its level's record:
// the names follow its own name (a type byte, then the name, each). GlobalData variables are kept by name
// across levels (at most 0x80, strings 16 bytes); LevelData ones are per record (at most 0x4ff in all). The
// scripts reach a variable by its index in the record of the object whose code runs (eval_obj).
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/script_vm.h"
#include "gow1/game/script_handlers.h"
#include "gow1/harness/harness_gow1.h"

namespace gowc::game {

void pending_add(LevelScriptObj* o, s32 priority);         // script_triggers.cpp 0x19ca0
u32 handler_instance_kept(LevelScriptObj* o);              // script_triggers.cpp 0x1a964

namespace {

ScriptVariables& sv() { return g_script_variables; }

VisitedRecord& record_of_running() {
    auto* o = reinterpret_cast<LevelScriptObj*>(sv().eval_obj.get());
    return g_visited_records[s16(o->record)];
}

u32 eval(LevelScriptObj* o, ScriptParam& p, u32 kind) {
    if (s32(p.code) != -1) {
        sv().eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}

// the declaring types' parameters after the base ones: the priority, then 16 initialisers
struct DeclareParams {
    ScriptParam priority;   // 0xa8 int
    ScriptParam init[16];   // 0xb0 run for their effect
};
DeclareParams& declare_params(LevelScriptObj* o) { return *reinterpret_cast<DeclareParams*>(o + 1); }

}  // namespace

// @gow1 00018538  a record's GlobalData indexes reserved up to first + count
void global_reserve(VisitedRecord* r, s32 first, s32 count) {
    if (s32(r->words[5]) == 0) r->words[4] = u32(sv().global_next);
    if (first + count <= s32(r->words[5])) return;
    r->words[5] = u32(first + count);
    sv().global_next = count + first + s32(r->words[4]);
}

// @gow1 00019520  ... LevelData ones
void level_reserve(VisitedRecord* r, s32 first, s32 count) {
    if (s32(r->words[7]) == 0) r->words[6] = u32(sv().level_next);
    if (s32(r->words[7]) < first + count) {
        r->words[7] = u32(first + count);
        sv().level_next = count + first + s32(r->words[6]);
        if (0x4ff < s32(sv().level_next)) std::puts("Too many LevelData variables!");
    }
}

// @gow1 0001959c  a record's GlobalData index named: the entry of that name, else the first free one (a
// string one gets the next text slot)
void global_declare(VisitedRecord* r, s32 index, const char* name, u8 type) {
    be<s16>& slot = sv().global_index[index + s32(r->words[4])];
    if (s16(slot) >= 0) return;
    u32 strings = 0;
    for (u32 i = 0;; ++i) {
        if (i >= 0x80) {   // (the PS3 goes on past the table, printing this for every entry)
            std::puts("Too many GlobalData variables!");
            return;
        }
        GlobalVar& g = sv().globals[i];
        if (g.name[0] == 0) {
            std::strcpy(g.name, name);
            g.type = type;
            if (type == engine::kScriptString) g.value = strings << 4;
            sv().global_count = s32(sv().global_count) + 1;
            slot = s16(i);
            return;
        }
        if (std::strcmp(g.name, name) == 0) {
            slot = s16(i);
            return;
        }
        if (g.type == engine::kScriptString) ++strings;
        if (i + 1 >= 0x80) std::puts("Too many GlobalData variables!");
    }
}

// @gow1 00018648  a record's LevelData index named
void level_declare(VisitedRecord* r, s32 index, const char* name, u8 type) {
    sv().levels[index + s32(r->words[6])].name_type = (addr_of(name) << 2) | (type & 3);
}

// @gow1 00018578
void global_defaults_set(u32 on) { sv().global_defaults = on; }

// @gow1 00018584  the running object's GlobalData variable `index`
GlobalVar* global_var(u32 index) {
    return &sv().globals[s16(sv().global_index[index + u32(record_of_running().words[4])])];
}

// @gow1 00018678  ... LevelData variable
LevelVar* level_var(u32 index) { return &sv().levels[index + u32(record_of_running().words[6])]; }

// the tables' slots

// @gow1 000185dc  (a string: its text)
void global_data_read(engine::ScriptVarTable*, u16 index, be<u32>* out) {
    GlobalVar* g = global_var(index);
    if (g->type != engine::kScriptString) {
        *out = u32(g->value);
        return;
    }
    *out = addr_of(&sv().global_strings[0][0] + u32(g->value));
}

// @gow1 0001af10  while defaults are given only the first write counts (and is kept as the default)
void global_data_write(engine::ScriptVarTable*, u16 index, u32 value) {
    GlobalVar* g = global_var(index);
    if (u32(sv().global_defaults) != 0) {
        if (g->has_initial) return;
        if (g->type != engine::kScriptString) g->initial = value;
        g->has_initial = 1;
    }
    if (g->type == engine::kScriptString) {
        char* base = &sv().global_strings[0][0];
        if (value == 0) {
            g->value = 0;
        } else {
            std::strncpy(base + u32(g->value), ptr<const char>(value), 0xf);
        }
        base[u32(g->value) + 0xf] = 0;
        return;
    }
    g->value = value;
}

// @gow1 000186b4 @gow2-open 000178ac
void level_data_read(engine::ScriptVarTable*, u16 index, be<u32>* out) {
    *out = u32(level_var(index)->value);
    // port debug aid: GOWC_VARGET=1 / harness var "var_log" prints a LevelData read (absolute slot) when its value
    // differs from the last one printed for that slot
    const bool varget = harness::g_var_var_log.get() != 0;
    if (varget) {
        static u32 seen[0x500];
        static bool init = false;
        if (!init) {
            for (u32& v : seen) v = 0xdeadbeefu;
            init = true;
        }
        const u32 slot = index + u32(record_of_running().words[6]);
        if (slot < 0x500 && seen[slot] != u32(*out)) {
            seen[slot] = u32(*out);
            std::fprintf(stderr, "varget LD slot %u (i%u + %u) = %d\n", slot, u32(index), slot - index, s32(u32(*out)));
        }
    }
}

// @gow1 0001bd04 @gow2-open 0001b684
void level_data_write(engine::ScriptVarTable*, u16 index, u32 value) {
    level_var(index)->value = value;
    const bool varget = harness::g_var_var_log.get() != 0;   // port debug aid (GOWC_VARGET / var_log)
    if (varget)
        std::fprintf(stderr, "varput LD slot %u (i%u) = %d\n", u32(index) + u32(record_of_running().words[6]), u32(index),
                     s32(value));
}

// @gow1 0034d880  (no functions)
void var_table_no_call(engine::ScriptVarTable*, u16, be<u32>*, be<u32>*) {}

namespace {

// the names after the object's own: a type byte and a name each
template <typename Declare>
void declare_all(LevelScriptObj* o, Declare declare) {
    const s16 first = s16(u16(o->rec_4a));
    const u16 count = u16(o->rec_4c);
    auto* p = ptr<const u8>(u32(g_script_entity_lists.handler_strings));
    if (!p || count == 0) return;
    VisitedRecord* r = &g_visited_records[s16(o->record)];
    for (u32 i = 0; i < count; ++i) {
        const char* name = reinterpret_cast<const char*>(p + 1);
        declare(r, first + s32(i), name, p[0]);
        p = reinterpret_cast<const u8*>(name) + std::strlen(name) + 1;
    }
}

void run_inits(LevelScriptObj* o) {
    DeclareParams& d = declare_params(o);
    for (auto& p : d.init) eval(o, p, engine::kScriptNone);
}

}  // namespace

// @gow1 0001db40  LevelData: 0 declared (waits for its level at priority + 1000); 1 its initialisers run
void level_data_message(LevelScriptObj* o, void*, s32 what) {
    if (what == 0) {
        level_reserve(&g_visited_records[s16(o->record)], s16(u16(o->rec_4a)), u16(o->rec_4c));
        declare_all(o, level_declare);
        pending_add(o, s32(eval(o, declare_params(o).priority, engine::kScriptInt)) + 1000);
        return;
    }
    if (what == 1 && handler_instance_kept(o) != 0) run_inits(o);
}

// @gow1 0001dd90  GlobalData: the same, at its priority, the initialisers giving the defaults
void global_data_message(LevelScriptObj* o, void*, s32 what) {
    if (what == 0) {
        global_reserve(&g_visited_records[s16(o->record)], s16(u16(o->rec_4a)), u16(o->rec_4c));
        declare_all(o, global_declare);
        pending_add(o, s32(eval(o, declare_params(o).priority, engine::kScriptInt)));
        return;
    }
    if (what == 1 && handler_instance_kept(o) != 0) {
        global_defaults_set(1);
        run_inits(o);
        global_defaults_set(0);
    }
}

}  // namespace gowc::game
