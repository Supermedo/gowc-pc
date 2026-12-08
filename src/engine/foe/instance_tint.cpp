// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: an instance's model parts tinted. Moved
// here from src/gow1/foe/ai_brain.cpp (GOW2 0x621c0 is GOW1 0x5f854 instruction for instruction;
// GOW2's actor_tint_tree2 0x64340 and the dead creature's fade 0xddfec use it).
#include "gow1/foe/ai_brain.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"

namespace gowc::foe {

// @gow1 0005f854 @gow2 000621c0  the colour (.xyz; .w kept) of every model part (class 15) of the instance
void instance_tint_models(engine::Instance* in, engine::Vec4 tint) {
    for (void* link = in->children[engine::child_slot(15)].get(); link;
         link = engine::obj_from_link(link)->sibling.get()) {
        auto* color = reinterpret_cast<engine::Vec4*>(reinterpret_cast<u8*>(engine::obj_from_link(link)) + 0xb0);
        color->x = f32(tint.x);
        color->y = f32(tint.y);
        color->z = f32(tint.z);
    }
}

}  // namespace gowc::foe
