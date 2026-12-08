// SuperMedo God of War Collection PC - decompiled GOW1: two light setters next to
// pooled_server.cpp's light code that nothing in GOW1 calls: a changed near / range value makes the lights'
// default level rebuild its table.
#include "gow1/engine/light.h"

extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_006a0fc8;   // the lights' default level (level_sets.cpp)
}

namespace gowc::engine {

// @gow1 00187fc0 @gow2 0027d2c4  the near distance (+0xc4); a change marks the lights dirty
void light_set_near(Light* l, f32 v) {
    if (f32(l->_c4[0]) == v) return;
    l->_c4[0] = v;
    static_cast<LightsLevel*>(g_006a0fc8.get())->dirty = 1;
}

// @gow1 00187fe4 @gow2 0027d2e8  the range (+0xcc); a change marks the lights dirty
void light_set_range(Light* l, f32 v) {
    if (f32(l->_c4[2]) == v) return;
    l->_c4[2] = v;
    static_cast<LightsLevel*>(g_006a0fc8.get())->dirty = 1;
}

}  // namespace gowc::engine
