// SuperMedo God of War Collection PC - decompiled GOW1: the action (slot 0x18) of the level script handler type
// 0x4d10d8 (init_d10d8 in script_handlers.cpp): a level object made at the handler's place, through a level
// object record on the stack and its respawn.
#include <bit>

#include "gow1/engine/script_vm.h"
#include "gow1/game/saved_level_obj.h"
#include "gow1/render/view.h"

namespace gowc::game {

engine::Mat4* handler_place(engine::Mat4* out, LevelScriptObj* o);   // 0x2779c script_start.cpp
u8* find_named_anim_record(const char* name);                         // 0x19210 script_misc_b.cpp
s32 anim_record_index_of(u8* record, const char* name, u8* obj);       // 0x1a77c script_misc_b.cpp

namespace {
// the type's parameters (11 from +0xa8, see init_d10d8), evaluated when they have code
u32 param_value(LevelScriptObj* o, u32 i, u32 kind) {
    ScriptParam& p = reinterpret_cast<ScriptParam*>(o + 1)[i];
    if (s32(p.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}
}  // namespace

// @gow1 0002887c  a level object made (at most the count parameter 7 times, 0: no limit): the definition named by
// parameter 0 ("go" + name), at the handler's place scaled by parameter 2 (its translation kept), its clip
// parameter 1 looked up in that object's animation record (in the handler's level), the script-started flag 10,
// and the "PushPull" / "Breakable" / "IO_CSM" words 3 / 4 / 5 with the state 6; the handler's listener id is
// its entity id. The record (anim time 0, rate 1, flags -1) is respawned at once and dropped.
void act_level_obj(LevelScriptObj* o, engine::Instance*, ScriptEntity*) {
    auto& count = *reinterpret_cast<be<s32>*>(reinterpret_cast<u8*>(o) + 0x100);
    const s32 max = s32(param_value(o, 7, engine::kScriptInt));   // 0xe0
    if (max != 0 && s32(count) >= max) return;
    count = s32(count) + 1;
    const f32 scale = std::bit_cast<f32>(param_value(o, 2, engine::kScriptFloat));   // 0xb8

    engine::Mat4 at;
    handler_place(&at, o);
    engine::Mat4 place;
    for (int i = 0; i < 16; ++i) place.m[i] = 0.0f;
    place.m[0] = scale;
    place.m[5] = scale;
    place.m[10] = scale;
    place.m[15] = 1.0f;
    engine::Mat4 scaled;
    render::mat4_mul(&scaled, &place, &at);
    for (int i = 0; i < 12; ++i) place.m[i] = scaled.m[i];
    for (int i = 12; i < 16; ++i) place.m[i] = at.m[i];

    u8* level = reinterpret_cast<u8*>((&g_visited_records[0] + s16(o->record))->level.get());
    const char* name = go_name(ptr<const char>(param_value(o, 0, engine::kScriptString)));   // 0xa8
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(level + 4);
    engine::ObjClass* lc = g_006cffd0[engine::obj_class(hdr->id)].get();
    lc->vt->slot_40(lc, hdr);
    u8* clips = find_named_anim_record(name);
    engine::ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
    const s32 clip = anim_record_index_of(clips, ptr<const char>(param_value(o, 1, engine::kScriptString)), level);
    const u16 handler = o->id;
    const u32 script_anim = param_value(o, 10, engine::kScriptBool);   // 0xf8
    const u32 listener = script_listener_id(reinterpret_cast<ScriptObj*>(o));
    const u32 push_pull = param_value(o, 3, engine::kScriptInt);   // 0xc0
    const u32 breakable = param_value(o, 4, engine::kScriptInt);   // 0xc8
    const u32 io_csm = param_value(o, 5, engine::kScriptInt);      // 0xd0
    const u32 state = param_value(o, 6, engine::kScriptInt);       // 0xd8
    SavedLevelObj rec;
    saved_level_obj_construct(&rec, handler, &place, name, s16(clip), s16(io_csm), s16(u16(listener)), 0xffffffffu,
                              0.0f, 1.0f, u8(script_anim), u16(listener), s16(push_pull), s16(breakable),
                              s16(io_csm), s16(state));
    saved_level_obj_respawn(&rec, o, nullptr, nullptr);
    rec.vt = &g_saved_level_obj_vt;
    rec.vt = &g_saved_obj_vt;   // (the inlined destructor)
}

}  // namespace gowc::game
