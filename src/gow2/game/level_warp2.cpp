// SuperMedo God of War Collection PC - decompiled GOW2: the level warp (GOW1 level_swap_b.cpp and
// internal3_call's functions 3 / 4). A load volume's script calls Internal3 function 4: the level it names is loaded
// into the other slot (0x1f8e8) and the slot to enter is noted (0x543398 +0x50, GOW1 Pandora 0x505028). Function 5
// then lets it be entered (0x575190) and asks for a script call (0x575194); the frame's script requests run 0x2c224:
// with both slots loading / loaded, the slots are switched and the hero is put at the new level's entry point whose
// "from" parameter names the old level (0x25ecc).
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/script_entities.h"
#include "gow2/game/level_system2.h"
#include "sdk/libc.h"

#include <cstdio>
#include <cstdlib>

extern "C" {
extern gowc::be<gowc::u32> g_00572178;   // the script object whose code runs (GOW1 eval_obj)
extern gowc::be<gowc::u32> g_005752c0;   // the level loaded by function 4 is active (GOW1 _d8)
extern gowc::be<gowc::u32> g_00575190;   // that level may be entered (GOW1 _dc)
extern gowc::be<gowc::u32> g_00575194;   // a script call requested (GOW1 script_call_request)
extern gowc::u8 g_00543398[0xa4];        // +0x50 the level slot to enter, -1 none (GOW1 g_pandora_00505028)
extern gowc::u8 g_0057524c[0x5c];        // list heads (script_handlers2.cpp): +0x28 the polled objects
}

namespace gowc::game {

const char* handler_level_name2(u32 obj);                         // 0x1f850 (script_spawn2.cpp)
void player_place_at2(u32 obj, const char* volume);               // 0x297b0 (script_spawn2.cpp)
void script_movie_cancel2();                                      // 0x18030 (script_entity_call2.cpp)
s32 level_slot_find2(const char* name);                           // 0x40d44 (level_queue2.cpp)
s32 level_load_pair2(const char* a, const char* b, s32 arg);      // 0x3f684 (level_queue2.cpp)
void level_slot_switch2(s32 slot);                                // 0x41b54 (level_queue2.cpp)

namespace {
be<s32>& slot_to_enter() { return *reinterpret_cast<be<s32>*>(g_00543398 + 0x50); }
LevelSlot2* slot(s32 i) { return level_system2().levels[i].get(); }
// a script object's string parameter at `off` (its code offset; -1: a constant) evaluated into off + 4, as the
// running object (code block at +0x60)
u32 param_eval(u32 o, u32 off) {
    auto& code = *ptr<be<s32>>(o + off);
    if (s32(code) != -1) {
        g_00572178 = o;
        auto* block = ptr<be<u32>>(o + 0x60);
        *ptr<be<u32>>(o + off + 4) = engine::script_eval(block, u32(*block) + u32(s32(code)), engine::kScriptString);
    }
    return u32(*ptr<be<u32>>(o + off + 4));
}
}  // namespace

// @gow2 0001f8e8  (Internal3 function 4; GOW1 inline in internal3_call) the level `lv` loaded next to this one and
// kept until function 5 says go. "Here" is the running object's level; with no object running, the slot (0, then 1)
// whose level's state has bit 4, when that slot is loading (else none). The other slot becomes the one to enter;
// 0x5752c0 is set when the new level's slot has started.
// @lib gow2 00373190 stricmp
void level_load_next2(const char* lv) {
    const char* here = nullptr;
    if (const u32 o = u32(g_00572178)) {
        here = handler_level_name2(o);
        if (sdk::stricmp(lv, here) == 0) return;
    } else {
        LevelSlot2* s = slot(0);
        engine::ObjClass* l = s->level.get();
        if (!l || !(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(l) + 8)) & 4)) {
            s = slot(1);
            l = s->level.get();
            if (l && !(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(l) + 8)) & 4)) l = nullptr;
        }
        if (l && (u32(s->flags) & kSlot2Loading)) here = s->name;
    }
    script_movie_cancel2();
    slot_to_enter() = 1 - level_slot_find2(here);
    g_00575190 = 0u;
    g_005752c0 = 0u;
    const s32 loaded = level_load_pair2(lv, here, 1);
    if (std::getenv("GOWC_LVLLOG"))   // (PC test aid, not PS3 code)
        std::fprintf(stderr, "lvlfn 4: level %s here %s enter slot %d load %d\n", lv, here ? here : "-",
                     s32(slot_to_enter()), loaded);
    if (loaded == 0) return;
    if (u32(slot(level_slot_find2(lv))->flags) & kSlot2Started) g_005752c0 = 1u;
}

// @gow2 0001fb60  (GOW1 handler_find 0x1f984; GOW2's polled list 0x575274, the name at +0x58) a polled handler by its
// name (null: any) in a level (null: any). Checked against the asm.
u32 handler_find2(const char* name, const char* level) {
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x28);
    for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
        const u32 o = *ptr<be<u32>>(addr_of(n) + 8);
        if (level && sdk::stricmp(handler_level_name2(o), level) != 0) continue;
        if (!name || sdk::stricmp(ptr<const char>(*ptr<be<u32>>(o + 0x58)), name) == 0) return o;
    }
    return 0;
}

// @gow2 00025ecc  (GOW1 level_entry_find 0x243d4) the handler the hero enters level `to` by, coming from level
// `from`: the first entry point (pick mode 2) of `to` whose "from" parameter (+0xa0) is `from`, else its first
// start point (pick mode 1); 0: neither
u32 level_entry_find2(const char* from, const char* to) {
    u32 start = 0;
    ListHead* list = reinterpret_cast<ListHead*>(g_0057524c + 0x28);
    for (ListHead* n = list->next.get(); n != list; n = n->next.get()) {
        const u32 o = *ptr<be<u32>>(addr_of(n) + 8);
        if (sdk::stricmp(handler_level_name2(o), to) != 0) continue;
        const u16 kind = *ptr<be<u16>>(o + 0x4c);
        if (kind == 1) {
            if (!start) start = o;
        } else if (kind == 2) {
            const u32 name = param_eval(o, 0xa0);
            if (name && sdk::stricmp(from, ptr<const char>(name)) == 0) return o;
        }
    }
    return start;
}

// @gow2 0002c224  (GOW1 level_swap_request_run 0x290fc) the frame's script call request: with a slot to enter, the
// level of function 4 active and allowed in (function 5), and both slots loading or loaded, the slots are switched
// and the hero is put at the new level's entry point (its +0xa8 parameter: the camera volume); then the warp state
// cleared. The request is always cleared.
void level_swap_request_run2() {
    const s32 to_slot = slot_to_enter();
    if (std::getenv("GOWC_LVLLOG"))   // (PC test aid, not PS3 code)
        std::fprintf(stderr, "level swap request: slot %d active %u enter %u flags %x %x\n", to_slot,
                     u32(g_005752c0), u32(g_00575190), u32(slot(0)->flags), u32(slot(1)->flags));
    if (to_slot >= 0 && u32(g_005752c0) != 0 && u32(g_00575190) != 0) {
        LevelSlot2* from = (u32(slot(1 - to_slot)->flags) & kSlot2Loading) ? slot(1 - to_slot) : nullptr;
        LevelSlot2* to = (u32(slot(to_slot)->flags) & kSlot2Loading) ? slot(to_slot) : nullptr;
        if (from && to) {
            level_slot_switch2(to_slot);
            const u32 o = level_entry_find2(from->name, to->name);
            if (std::getenv("GOWC_LVLLOG"))   // (PC test aid, not PS3 code)
                std::fprintf(stderr, "level swap: %s -> %s entry %s\n", from->name, to->name,
                             o ? ptr<LevelScriptObj>(o)->name.get() : "-");
            if (o) player_place_at2(o, ptr<const char>(param_eval(o, 0xa8)));
            g_00575190 = 0u;
            slot_to_enter() = -1;
            g_005752c0 = 0u;
        }
    }
    g_00575194 = 0u;
}

}  // namespace gowc::game
