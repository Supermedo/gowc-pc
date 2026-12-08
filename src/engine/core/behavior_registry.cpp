// SuperMedo God of War Collection PC - the registry of behaviour types: the parts GOW1 and GOW2 share (split
// from src/gow1/core/behavior_types.cpp, which keeps the GOW1-only rest; see its header).
#include "gow1/core/behavior_types.h"

namespace gowc::behavior {

Registry g_registry;   // @gow1 00698748 @gow2 007eed08

// @gow1 00165c18 @gow2 0025ba48
bool register_type(BehaviorType* t) {
    s8 n = g_registry.count;
    if (n < 0) return false;
    g_registry.types[u8(n)] = t;
    g_registry.count = s8(n + 1);
    return true;
}

// @gow1 00165d18 @gow2 0025ba80
void* create(int index) {
    BehaviorType* t = g_registry.types[index];
    return t->vt->create(t);
}

}  // namespace gowc::behavior
