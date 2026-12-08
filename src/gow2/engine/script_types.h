// SuperMedo God of War Collection PC - decompiled GOW2: the script type descriptors (script_types.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct C4Obj;
using C4Fn = void(C4Obj*);

// a script type (0x1c): the C4 callbacks of the objects the levels make under its name
struct ScriptTypeDesc {
    bfn<C4Fn> _00;       // 0x00 (the screen effects set it after registering)
    bfn<C4Fn> first;     // 0x04
    be<u32> _08;
    bfn<C4Fn> run;       // 0x0c
    be<u32> _10, _14;
    bfn<C4Fn> release;   // 0x18
};
GOWC_SIZE(ScriptTypeDesc, 0x1c);

ScriptTypeDesc* script_type_alloc();   // 0x250480 from the descriptors' pool
void script_type_register_run(const char* name, C4Fn* run);   // 0x2504f0

}  // namespace gowc::engine
