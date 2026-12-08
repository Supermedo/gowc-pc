// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): the class managers' update and the
// shutdown after the main loop. Moved verbatim from src/gow1/engine/main_loop.cpp so gow2
// builds them too; the loop itself differs in GOW2 and stays there.
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::render {
void render_shutdown();   // 0x14f43c screen_fade.cpp
}

namespace gowc::engine {

// @gow1 001bd760 @gow2 002b2274  every class manager, through class 0: a pause or resume asked for is applied first, then
// the update of class 5 (whose update_all walks the classes)
void classes_update() {
    auto* reg = static_cast<ClassRegistry*>(g_006cffd0[0].get());
    if (u32(reg->pause_requested))
        reg->vt->pause_all(reg);
    else if (u32(reg->resume_requested))
        reg->vt->resume_all(reg);
    ObjClass* c = g_006cffd0[5].get();
    c->vt->update_all(c);
}

// @gow1 001bdf54 @gow2 002b2a64
void main_shutdown() { render::render_shutdown(); }

}  // namespace gowc::engine
