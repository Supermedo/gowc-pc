// SuperMedo God of War Collection PC - decompiled GOW1: the AI decision trees (0x13838-0x14bb0) the "DTre"
// tweak template's instances hold: a ring of nodes (each a value or a script), shown in the VFS as a
// variable of kind 0xb ("DecisionTree").
#pragma once
#include "gowc/types.h"
#include "gow1/vfs/variables.h"

namespace gowc::game {

// a node (0x18 bytes, from the AI pool 0): kind 0 three numbers, kind 1 a script object
struct DtNode {
    bep<DtNode> next;     // 0x00
    bep<DtNode> prev;     // 0x04
    u8 kind;              // 0x08
    u8 _09[3];
    be<u32> a;            // 0x0c kind 1: the script object (its table's slot 1 destroys it)
    be<u32> b;            // 0x10
    be<u32> c;            // 0x14
};
GOWC_SIZE(DtNode, 0x18);

struct DecisionTree;
struct DecisionTreeVt {
    void (*dtor)(DecisionTree* self);      // 0x00
    void (*destroy)(DecisionTree* self);   // 0x04
};
struct DecisionTree {
    bep<const DecisionTreeVt> vt;   // 0x00
    bep<DtNode> next;               // 0x04 the ring (empty: points at +4)
    bep<DtNode> prev;               // 0x08
    u8 _0c[4];
};
GOWC_SIZE(DecisionTree, 0x10);

// a script node's object (0x2c bytes, from 0x560850): its name and three rings read from the tweak stream
struct DtStep {             // 0x1c bytes (pool 0x560854)
    bep<DtStep> next, prev;
    be<u32> w08;            // 0x08
    be<u16> h[7];           // 0x0c (the last only in '#' streams)
    u8 _1a[2];
};
GOWC_SIZE(DtStep, 0x1c);
struct DtLink {             // 0x10 bytes (pool 0x560858)
    bep<DtLink> next, prev;
    be<u32> w08;            // 0x08
    be<u16> h0c;            // 0x0c
    u8 _0e[2];
};
GOWC_SIZE(DtLink, 0x10);
struct DtScript;
struct DtScriptVt {
    void (*dtor)(DtScript* self);      // 0x00
    void (*destroy)(DtScript* self);   // 0x04
};
struct DtScript {
    bep<const DtScriptVt> vt;             // 0x00
    char name[16];                        // 0x04
    bep<DtStep> steps_next, steps_prev;   // 0x14
    bep<DtLink> a_next, a_prev;           // 0x1c
    bep<DtLink> b_next, b_prev;           // 0x24
};
GOWC_SIZE(DtScript, 0x2c);
DtScript* dt_script_alloc();                                   // 0xb74a8
void dt_script_construct(DtScript* s);                         // 0xb7524
void dt_script_load(DtScript* s, vfs::Stream* st, u32 tagged); // 0xb78e8 (reading only)

void decision_tree_construct(DecisionTree* t);   // 0x13838
void decision_tree_destruct(DecisionTree* t);    // 0x13d3c
void* dtre_instance_alloc();                     // 0x13e38 (0x24 bytes, AI pool 1)
void dtre_instance_free(void* p);                // 0x13d5c
vfs::Var* decision_tree_var_alloc();             // 0x13eb4 (0x1c bytes, AI pool 2)
void decision_tree_changed(vfs::Var* v);         // 0x13bac (nothing)
extern const vfs::VarVt g_decision_tree_var_vt;  // 0x4d0f60

}  // namespace gowc::game
