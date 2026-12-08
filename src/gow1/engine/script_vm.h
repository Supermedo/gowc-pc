// SuperMedo God of War Collection PC - decompiled GOW1: the script value machine (0x1ace48-0x1ae7bc). Level
// scripts, trigger conditions and class-4 object scripts are byte code run on a small value stack; values are
// read from and written to the registered variable tables (0x6cf90c) by a 16-bit operand: table in the top
// 4 bits, index in the low 12.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// the type of a stack value (and the kind of result a caller wants)
enum ScriptType : u32 {
    kScriptFloat = 0,
    kScriptInt = 1,
    kScriptBool = 2,
    kScriptString = 3,   // a pointer
    kScriptNone = 4,     // run for the side effects (the result is 0)
};

// A variable table (GlobalData, LevelData, Entity, Internal3, ...): its variables by index.
struct ScriptVarTable;
struct ScriptVarTableVt {
    void (*slot_00)(ScriptVarTable*);                                   // 0x00
    void (*read)(ScriptVarTable*, u16 index, be<u32>* out);             // 0x04
    void (*write)(ScriptVarTable*, u16 index, u32 value);               // 0x08
    void (*call)(ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack);   // 0x0c a function; its
                                                                        //   arguments are on the value stack
};
struct ScriptVarTable {
    bep<const ScriptVarTableVt> vt;   // 0x00
};

// The value stack a table function gets (script_eval's own): its arguments are the top values, the last
// argument on top; the function pops them by lowering `n`.
struct ScriptStack {
    be<u32> v[64];   // 0x000
    u8 t[64];        // 0x100 the values' ScriptType
    s32 n;           // 0x140 the values on it (native: the stack lives only on the port's own frame)
};

// The 16 registered tables and the registers behind them (table numbers 9..15 all name the registers).
// Table 8 is the HFSM whose handlers run now (g_behaviour_setups.current_hfsm, its vtable slots 0x0c read
// and 0x10 write).
struct ScriptTables {
    bep<ScriptVarTable> tables[16];   // 0x00 (0x6cf90c)
    be<u32> regs[0xf0];               // 0x40 (0x6cf94c)
};
GOWC_SIZE(ScriptTables, 0x400);
extern ScriptTables g_script_tables;   // 0x6cf90c

// runs code from `pc` (0: the start, *code) to its end and gives the last popped value as `kind`;
// *code is the base string operands are relative to
u32 script_eval(be<u32>* code, u32 pc, u32 kind);    // 0x1ad104
// the code base of a block (its 2-byte header skipped)
void script_code_set(be<u32>* code, u32 block);      // 0x1acdd4

}  // namespace gowc::engine
