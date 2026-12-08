// SuperMedo God of War Collection PC - decompiled GOW1: the level slot swap.
// When the hero crosses into the other loaded level, the scripts set the Pandora word (0x505028: the slot to
// enter) and the two request words (+0xd8 / +0xdc of the script lists). The frame's script requests
// (0x292b0) then swap the slots: the old level left and deactivated, the new one activated and entered, and the
// hero put at the new level's entry point whose "from" parameter names the old level.
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/level_system.h"
#include "gow1/game/script_entities.h"
#include "sdk/libc.h"

namespace gowc::game {

extern be<s32> g_pandora_00505028;   // 0x505028 (behaviours.cpp): the level slot to enter, -1 none

// script_start.cpp
const char* handler_level_name(LevelScriptObj* o);                // 0x1f7ec
void player_place_at(LevelScriptObj* o, const char* volume);      // 0x282a8
// level_queue.cpp
void level_deactivate(engine::ObjClass* level);                   // 0x35384

namespace {
// the handler kinds (LevelScriptObj::rec_4c) this looks at
constexpr u16 kHandlerStart = 1;   // a level's start point
constexpr u16 kHandlerEntry = 2;   // an entry point: its string parameter at +0xa8 names the level it is entered from
// a handler's string parameters after the base ones (+0xa8 and +0xb0)
ScriptParam& handler_param(LevelScriptObj* o, int i) { return reinterpret_cast<ScriptParam*>(o + 1)[i]; }
u32 handler_param_eval(LevelScriptObj* o, int i) {
    ScriptParam& p = handler_param(o, i);
    if (s32(p.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), engine::kScriptString);
    }
    return u32(p.value);
}
}  // namespace

// @gow1 000243d4  the handler the hero enters level `to` by, coming from level `from`: the first entry point
// of `to` whose "from" parameter is `from`, else its first start point (null: neither)
LevelScriptObj* level_entry_find(const char* from, const char* to) {
    LevelScriptObj* start = nullptr;
    ListHead& list = g_script_entity_lists.list_539518;
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* o = static_cast<LevelScriptObj*>(reinterpret_cast<ValueNode*>(n)->value.get());
        if (sdk::stricmp(handler_level_name(o), to) != 0) continue;
        const u16 kind = o->rec_4c;
        if (kind == kHandlerStart) {
            if (!start) start = o;
        } else if (kind == kHandlerEntry) {
            const u32 name = handler_param_eval(o, 0);
            if (name && sdk::stricmp(from, ptr<const char>(name)) == 0) return o;
        }
    }
    return start;
}

// @gow1 00037bb4  the level slots swapped: the other slot's level left and deactivated (when active), this
// slot's level activated (when not) and entered. Going from athn07 into athn06c clears the new level's state
// bit 0x10 and asks the class registry to resume every class.
void level_slots_swap(s32 slot) {
    LevelSystem& ls = g_level_system;
    const s32 other = 1 - slot;
    LevelSlot* from = ls.levels[other].get();
    LevelSlot* to = ls.levels[slot].get();
    bool athn06c = false;
    if (sdk::stricmp(from->name, "athn07") == 0) athn06c = sdk::stricmp(to->name, "athn06c") == 0;
    engine::ObjClass* old_level = from->level.get();
    bool left = false;
    if (u16(old_level->hdr.state) & engine::kObjStateActive) {
        level_slot_leave(other);
        level_deactivate(old_level);
        left = true;
    }
    engine::ObjClass* level = ls.levels[slot]->level.get();
    if (!(u16(level->hdr.state) & engine::kObjStateActive)) {
        level_activate(level);
        if (athn06c && (u16(level->hdr.state) & 0x10)) {
            level->hdr.state = u16(u16(level->hdr.state) & ~0x10u);
            static_cast<engine::ClassRegistry*>(g_006cffd0[0].get())->resume_requested = 1;
        }
    } else if (!left) {
        return;
    }
    level_slot_enter(slot);
}

// @gow1 000290fc  (each frame, from the script requests) with a slot to enter and both requests set, and both
// level slots loaded (flag 1): the slots swapped and the hero put at the entry point of the new level (its
// +0xb0 parameter: the camera volume); then the requests cleared. The script call request is always cleared.
void level_swap_request_run() {
    const s32 slot = g_pandora_00505028;
    ScriptEntityLists& l = g_script_entity_lists;
    if (slot >= 0 && u32(l._d8) != 0 && u32(l._dc) != 0) {
        LevelSystem& ls = g_level_system;
        LevelSlot* from = (u32(ls.levels[1 - slot]->flags) & 1) ? ls.levels[1 - slot].get() : nullptr;
        LevelSlot* to = (u32(ls.levels[slot]->flags) & 1) ? ls.levels[slot].get() : nullptr;
        if (from && to) {
            level_slots_swap(slot);
            if (LevelScriptObj* o = level_entry_find(from->name, to->name)) {
                const u32 volume = handler_param_eval(o, 1);
                player_place_at(o, ptr<const char>(volume));
            }
            l._dc = 0;
            g_pandora_00505028 = -1;
            l._d8 = 0;
        }
    }
    g_script_variables.script_call_request = 0;
}

}  // namespace gowc::game
