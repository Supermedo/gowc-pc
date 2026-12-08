// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: an emitter bound to its particle
// system (moved from src/gow1/particle/emitter.cpp; GOW2 0x2ce0d4 is the same code with the
// GOW2 Emitter layout, gow1/particle/emitter.h).
#include "gow1/particle/emitter.h"

namespace gowc::particle {

using engine::C13Part;

// The particle system's format says which orientation field the particles have (a field code & 3 below 2 is
// in a stream; 2 means the field is not there): field 7 -> row 5, 8 -> row 4, 6 and 4 -> row 3, 6 -> row 1,
// 4 -> row 2, none -> row 0 (no writer).
// @gow1 001ed07c @gow2 002ce0d4
void emitter_bind(Emitter* o, C13Part* system) {
    o->system = system;
    const engine::C13Obj* def = engine::c13_def(system);
    if (f32(def->fade_near) >= 0.0f && f32(def->fade_far) >= 0.0f) o->flags = u32(o->flags) | kEmitterFade;
    const u8* fmt = engine::c13_format(o->system.get());
    o->xform_field = -1;
    const auto present = [&](int i) { return (fmt[i] & 3) <= 1; };
    u32 row;
    if (present(7)) {
        o->xform_field = 7;
        row = 5;
    } else if (present(8)) {
        o->xform_field = 8;
        row = 4;
    } else if (present(6)) {
        if (present(4)) {
            o->xform_field = 4;
            row = 3;
        } else {
            o->xform_field = 6;
            row = 1;
        }
    } else {
        row = 0;
        if (present(4)) {
            o->xform_field = 4;
            row = 2;
        }
    }
    o->xform = reinterpret_cast<void*>(g_emitter_xforms[row * 6 + u32(o->xform_kind)]);
}

}  // namespace gowc::particle
