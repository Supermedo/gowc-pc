// SuperMedo God of War Collection PC - decompiled GOW1: absolute location-path execution
// (TinyXPath xpath_processor helper at 0x30e19c). Walks RelativeLocationPath actions under `/`
// and runs execute_step for each.
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

using gowc::xml::action_store_get;
using gowc::xml::StdString;
using gowc::xml::str_construct;
using gowc::xml::str_destruct;

// Execute an AbsoluteLocationPath: for each RelativeLocationPath (construct 3) in the action
// window ending at `end_pos`, call execute_step. `abbrev` selects whether the first slot is
// position-2 (//) or position-1 (/).
// @gow1 0030e19c @gow2 0035f054
void processor_execute_absolute(XPathProcessor* self, s32 end_pos, s32 do_it, u8 abbrev) {
    if (!do_it) return;

    ActionStore* store = &self->actions;
    s32 pos = s32(store->position) - (abbrev ? 2 : 1);

    StdString lit;
    str_construct(&lit);

    s32 action = 0, sub = 0, variable = 0;
    s32 scratch = abbrev ? -1 : 0;
    u8 saw_rel = 0;

    action_store_get(store, pos, &action, &sub, &variable, &lit);
    if (action == kXcRelativeLocationPath) {
        saw_rel = 1;
        store->position = variable - 1;
        scratch = abbrev ? -1 : 0;
        processor_execute_step(self, &scratch, 0);
    } else {
        store->position = pos;
        scratch = abbrev ? -1 : 0;
        processor_execute_step(self, &scratch, 0);
    }

    for (;;) {
        --pos;
        action_store_get(store, pos, &action, &sub, &variable, &lit);
        if (action != kXcRelativeLocationPath) break;
        store->position = variable - 1;
        processor_execute_step(self, &scratch, 0);
    }

    if (saw_rel && action == kXcRelativeLocationPath) {
        store->position = pos;
        processor_execute_step(self, &scratch, 0);
    }

    store->position = end_pos - 1;
    str_destruct(&lit);
}

}  // namespace gowc::xpath
