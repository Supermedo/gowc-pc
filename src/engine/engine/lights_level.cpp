// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the lights' level slots (class 6; light.h), split
// from src/gow1/engine/level_sets.cpp: the same code in both games.
#include "gow1/engine/level_set.h"
#include "gow1/engine/light.h"
#include "gow1/engine/sphere_table.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_006a0fc8;   // the lights' default level
}

namespace gowc::engine {

// @gow1 00187d28 @gow2 0027d028  (moved from src/gow1/engine/pooled_server.cpp) a light moved (the lights rebuilt when it really moved)
void light_set_pos(Light* l, Vec4 p) {
    if (f32(l->pos[0]) == f32(p.x) && f32(l->pos[1]) == f32(p.y) && f32(l->pos[2]) == f32(p.z) &&
        f32(l->pos[3]) == f32(p.w))
        return;
    l->pos[0] = p.x;
    l->pos[3] = p.w;
    l->pos[1] = p.y;
    l->pos[2] = p.z;
    static_cast<LightsLevel*>(g_006a0fc8.get())->dirty = 1;
}


// @gow1 00188cbc  a light may leave: the lights need a rebuild
bool lights_can_deactivate(ObjClass*, ObjHdr*) {
    static_cast<LightsLevel*>(g_006a0fc8.get())->dirty = 1;
    return true;
}

// lights_can_deactivate: src/engine/engine/lights_level.cpp
// @gow1 00188ca4 @gow2 0027de64 @gow2 0027de7c  a light may come in: the lights need a rebuild
bool lights_can_activate(ObjClass*, ObjHdr*) {
    static_cast<LightsLevel*>(g_006a0fc8.get())->dirty = 1;
    return true;
}

// @gow1 0018917c @gow2 0027e460  the base's deactivate, then the lights need a rebuild (+0x40)
bool lights_level_can_deactivate(ObjClass* c, ObjHdr* o) {
    if (!level_base_can_deactivate(c, o)) return false;
    reinterpret_cast<LightsLevel*>(c)->dirty = 1;
    return true;
}

// lights_level_can_deactivate: src/engine/engine/lights_level.cpp
// @gow1 0018906c @gow2 0027e350  the base's activate, the same
bool lights_level_can_activate(ObjClass* c, ObjHdr* o) {
    if (!level_base_can_activate(c, o)) return false;
    reinterpret_cast<LightsLevel*>(c)->dirty = 1;
    return true;
}

void lights_level_free_table(ObjClass* c) {
    auto* l = reinterpret_cast<LightsLevel*>(c);
    if (SphereTable* t = ptr<SphereTable>(u32(l->_3c))) {
        sphere_table_free(t);
        mem::free_checked(t);
    }
}

// lights_level_free_table: src/engine/engine/lights_level.cpp
// @gow1 00189f00 @gow2 0027e5e8 @gow1 00189f7c @gow2 0027f470
void lights_level_dtor(ObjClass* c) {
    lights_level_free_table(c);
    level_base_dtor(c);
}

// lights_level_dtor: src/engine/engine/lights_level.cpp
// @gow1 00189304 @gow2 0027f4ec
void lights_level_destroy_self(ObjClass* c) {
    lights_level_dtor(c);
    mem::free_checked(c);
}

// @gow1 003932c0 @gow2 0042ab10  @gow1 0039323c @gow2 0042aa8c (the class set's)
void lights_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}

}  // namespace gowc::engine
