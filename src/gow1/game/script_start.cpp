// SuperMedo God of War Collection PC - decompiled GOW1: the player put at a level's start point
// (0x285c8): the start points are the polled level script objects (type 0x4d1128, list_539518) of mode 1,
// found by the name of their world level; the player's actor takes the point's place (turned to keep its
// heading while it moves), the level is told, and the point's linked triggers fire on the player.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/pc_frames.h"
#include "gow1//core/trig.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_handlers.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/render/view.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/level_system.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

// not decompiled yet
extern "C" {
extern gowc::be<gowc::u32> g_player_obj;   // the player object (+4 its actor)
extern gowc::be<gowc::u32> g_hero_cam;   // the camera is up
extern gowc::be<gowc::f32> g_0052b750;              // the frame step
}

namespace gowc::game {

void cam_volume_select(const char* name, u32 cut);   // hero_camera.cpp 0x517b0
void hero_cam_follow_place(const engine::Mat4* from, const engine::Mat4* to);   // hero_camera.cpp 0x53bc8
void script_movie_cancel();                     // script_requests.cpp 0x18c0c
void trophy_movie(const char* name);            // trophy_watch.cpp 0xfe4a4
extern be<s32> g_pandora_00505028;              // behaviours.cpp

namespace {

engine::ObjClass* level_of(engine::Instance* in) {
    engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
    return static_cast<engine::ObjClass*>(c1->vt->slot_50(c1, in));
}
engine::ObjClass* world_level_of(engine::Instance* in) {
    return reinterpret_cast<engine::NodeLevel*>(level_of(in))->parent.get();
}

}  // namespace

// @gow1 0001eda0  a movie asked for by name (mode: its start flags' index): not the one already named. The
// queued one is dropped; with more than ~3.1 MB free in the Levels heap it is requested at once, else the level
// slot the running script object's level is not in is unloaded first (-1: neither slot)
void movie_request(const char* name, s32 mode) {
    if (name[0] == 0) return;
    ScriptVariables& v = g_script_variables;
    ScriptEntityLists& l = g_script_entity_lists;
    if (sdk::stricmp(v.movie_name, name) == 0) return;
    script_movie_cancel();
    std::strncpy(v.movie_name, name, 9);
    v.movie_name[9] = 0;
    v.movie_kind = u8(mode);
    mem::Heap* heap = g_level_system.levels_heap.get();
    l.movie_flags = addr_of(heap);   // (the heap the movie will play from)
    if (s32(mem::heap_largest_free(heap, 8)) > 0x31e417) {
        l.movie_request = 1;
        return;
    }
    engine::ObjClass* c1 = g_006cffd0[1].get();
    auto* obj = reinterpret_cast<u8*>(v.eval_obj.get());
    auto* lvl = static_cast<u8*>(
        c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(*reinterpret_cast<be<u32>*>(obj + 0x58)))));
    const u32 here = *reinterpret_cast<be<u32>*>(lvl + 0x88);
    auto level_of_slot = [](u32 i) {
        return u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g_level_system.levels[i].get()) + 0x5c));
    };
    s32 other;
    if (level_of_slot(0) == here) other = 1;
    else if (level_of_slot(1) == here) other = 0;
    else other = -1;
    level_slot_post_activate(other, 3);
    l._dc = 0;
    l._d8 = 0;
    g_pandora_00505028 = -1;
}

// @gow1 0001ef44  a movie played now (see movie_request); `wait` 1: the script waits for its end
void movie_play(const char* name, s32 mode, u32 wait) {
    if (name[0] != 0) movie_request(name, mode);
    ScriptVariables& v = g_script_variables;
    if (v.movie_name[0] == 0) return;
    g_script_entity_lists._e0 = wait;
    trophy_movie(v.movie_name);
    v.movie_waiting = 1;
}

namespace {
// the arguments on the value stack, popped from the top
struct EntityArgs {
    engine::ScriptStack* s;
    u32 pop() { return u32(s->v[--s->n]); }
    f32 popf() {
        const u32 v = pop();
        f32 f;
        std::memcpy(&f, &v, 4);
        return f;
    }
};
u32 bits_of(f32 f) {
    u32 v;
    std::memcpy(&v, &f, 4);
    return v;
}
f32 float_of(u32 v) {
    f32 f;
    std::memcpy(&f, &v, 4);
    return f;
}
s32 fctiwz(f32 x) {
    if (!(x == x)) return s32(0x80000000u);
    if (x >= 2147483648.0f) return 0x7fffffff;
    if (x <= -2147483648.0f) return s32(0x80000000u);
    return s32(x);
}
// the fade's length in frames; a fade already running keeps its progress in proportion
void fade_set_frames(ScriptVariables& v, f32 seconds) {
    // PC: at an unlocked frame rate the length is in 60 Hz frames (the step taken back to a 60 Hz frame), as
    // script_fade_update counts them; locked, the PS3 line
    const s32 n = fctiwz(seconds * engine::g_pc_frames / f32(g_0052b750));
    const s32 old = v.fade_frames;
    if (old == 0) {
        v.fade_frame = 0;
        v.fade_frames = n;
        return;
    }
    v.fade_frames = n;
    v.fade_frame = s32(u32(n) * u32(old - s32(v.fade_frame))) / old;
}
}  // namespace

// @gow1 0001efb8  the Entity variable table's functions (its vtable 0x4d0fc8 slot 0x0c): 17 of them, the
// arguments on the value stack (the last on top), the result in `out` (0 unless one is given). The table's
// variables are the screen fade (+0x4134..)
void entity_vars_call(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack) {
    EntityArgs a{reinterpret_cast<engine::ScriptStack*>(stack)};
    ScriptVariables& v = g_script_variables;
    *out = 0;
    switch (index) {
    case 0: {   // the smaller (the second when they compare equal or unordered)
        const f32 y = a.popf();
        const u32 x = a.pop();
        *out = y > float_of(x) ? x : bits_of(y);
        return;
    }
    case 1: {   // the larger
        const f32 y = a.popf();
        const u32 x = a.pop();
        *out = y >= float_of(x) ? bits_of(y) : x;
        return;
    }
    case 2: {   // clamp(x, lo, hi)
        const u32 hi = a.pop();
        const f32 lo = a.popf();
        const f32 x = a.popf();
        const f32 m = lo < x ? x : lo;
        *out = m >= float_of(hi) ? hi : bits_of(m);
        return;
    }
    case 3: {   // a random value in [lo, hi)
        const f32 hi = a.popf();
        const f32 lo = a.popf();
        *out = bits_of(std::fma(engine::rng_next(&engine::g_rng), hi - lo, lo));
        return;
    }
    case 4:   // square root
        *out = bits_of(std::sqrt(a.popf()));
        return;
    case 5: {   // the screen fades in from a colour over a time (not while already fading in)
        const f32 t = a.popf();
        const f32 b = a.popf();
        const f32 g = a.popf();
        const f32 r = a.popf();
        if (u32(v.fade_mode) == 1) return;
        v.fade_rgb[2] = b;
        v.fade_rgb[1] = g;
        v.fade_rgb[0] = r;
        v.fade_mode = 1;
        fade_set_frames(v, t);
        return;
    }
    case 6: {   // ... and out again (only after a fade in)
        const f32 t = a.popf();
        if (u32(v.fade_mode) != 1) return;
        v.fade_mode = 2;
        fade_set_frames(v, t);
        return;
    }
    case 7: {   // the instance of that name (a "go" prefix of its name skipped), else 0
        const char* name = ptr<const char>(a.pop());
        engine::ObjClass* c1 = g_006cffd0[1].get();
        const u32 n = engine::instance_set_count(c1);
        if (s32(n) <= 0) return;
        for (u32 i = 0; i < n; ++i) {
            engine::Instance* in = engine::instance_set_nth(c1, i);
            u8* def = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0x1c)));
            const char* nm = reinterpret_cast<const char*>(def + 0xc);
            if (nm[0] == 'g' && nm[1] == 'o') nm += 2;
            if (sdk::stricmp(name, nm) == 0) {
                *out = addr_of(in);
                return;
            }
        }
        return;
    }
    case 8:   // five arguments dropped
        a.s->n -= 5;
        return;
    case 9:
    case 10:
    case 11:
    case 12: {   // the running object's argument 0..2
        const u32 k = a.pop();
        if (k > 2) return;
        *out = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(v.eval_obj.get()) + 0x60 + k * 4);
        return;
    }
    case 13:   // a movie played (mode 0, no wait)
        movie_play(ptr<const char>(a.pop()), 0, 0);
        return;
    case 14: {   // a movie asked for: flag 0 -> mode 2, else 0
        const s32 flag = s32(a.pop());
        const char* name = ptr<const char>(a.pop());
        movie_request(name, flag == 0 ? 2 : 0);
        return;
    }
    case 15:   // back to the game's start
        g_script_entity_lists.req_new_game = 1;
        return;
    case 16: {   // a movie asked for with a mode
        const s32 mode = s32(a.pop());
        const char* name = ptr<const char>(a.pop());
        movie_request(name, mode);
        return;
    }
    default:
        return;
    }
}

// @gow1 0001f7ec  the name of a handler's world level (its definition's +0x34; past a "WAD_" prefix)
const char* handler_level_name(LevelScriptObj* o) {
    auto* w = reinterpret_cast<u8*>(world_level_of(o->instance.get()));
    u8* def = ptr<u8>(*reinterpret_cast<be<u32>*>(w + 0x34));
    const char* name = reinterpret_cast<const char*>(def + 0x34);
    if (std::strncmp(name, "WAD_", 4) == 0) name = reinterpret_cast<const char*>(def + 0x38);
    return name;
}

// @gow1 0001f884  the start point of a level (null: the first one), mode 1
LevelScriptObj* start_point_find(const char* level) {
    ListHead& list = g_script_entity_lists.list_539518;
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* o = static_cast<LevelScriptObj*>(reinterpret_cast<ValueNode*>(n)->value.get());
        if (level && sdk::stricmp(handler_level_name(o), level) != 0) continue;
        if (s16(u16(o->rec_4c)) == 1) return o;
    }
    return nullptr;
}

// @gow1 0001f984  a polled handler by its name (null: any) in a level (null: any)
LevelScriptObj* handler_find(const char* name, const char* level) {
    ListHead& list = g_script_entity_lists.list_539518;
    for (ListHead* n = list.next.get(); n != &list; n = n->next.get()) {
        auto* o = static_cast<LevelScriptObj*>(reinterpret_cast<ValueNode*>(n)->value.get());
        if (level && sdk::stricmp(handler_level_name(o), level) != 0) continue;
        if (!name || sdk::stricmp(o->name.get(), name) == 0) return o;
    }
    return nullptr;
}

// @gow1 0002779c  a handler's place: its joint's world matrix times its own, the axes made unit length
engine::Mat4* handler_place(engine::Mat4* out, LevelScriptObj* o) {
    engine::Model* m = o->instance->model.get();
    const u16 joint = o->joint;
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    engine::Mat4 r;
    render::mat4_mul(&r, reinterpret_cast<const engine::Mat4*>(o->xform), &m->world_joints.get()[joint]);
    auto* rf = reinterpret_cast<be<f32>*>(&r);
    auto* of = reinterpret_cast<be<f32>*>(out);
    for (int row = 0; row < 3; ++row) {
        const f32 x = rf[row * 4], y = rf[row * 4 + 1], z = rf[row * 4 + 2];
        const f32 k = 1.0f / std::sqrt(z * z + x * x + y * y);
        for (int c = 0; c < 4; ++c) of[row * 4 + c] = k * f32(rf[row * 4 + c]);
    }
    for (int c = 0; c < 4; ++c) of[12 + c] = rf[12 + c];
    return out;
}

// @gow1 0002163c  the camera volume named for a handler taken (inside its world level; it cuts when a
// movie ended this frame or the last)
void handler_camera_select(LevelScriptObj* o, const char* volume) {
    if (!volume) return;
    ScriptEntityLists& l = g_script_entity_lists;
    const bool cut = u32(l.now) <= u32(l.movie_end_stamp) + 1;
    engine::ObjClass* w = world_level_of(o->instance.get());
    engine::ObjClass* m = engine::obj_class_of(&w->hdr);
    m->vt->slot_40(m, &w->hdr);
    cam_volume_select(volume, cut ? 1 : 0);
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
}

// @gow1 00023dec  a handler's run: its linked handlers (record handlers by index) fire on the entity
void handler_links_fire(LevelScriptObj* o, ScriptEntity* e) {
    const u32 n = u16(o->link_count);
    VisitedRecord& r = g_visited_records[s16(o->record)];
    for (u32 i = 0; i < n; ++i) {
        LevelScriptObj* t = r.handlers.get()[u16(o->links.get()[i])].get();
        if (t) trigger_fire(t, e);
    }
}

// @gow1 000282a8  the player's actor put at a start point; moving faster than 2 (or turning, when nearly
// still) it is turned so that its heading is kept relative to its motion
void player_place_at(LevelScriptObj* o, const char* volume) {
    u8* actor = ptr<u8>(*ptr<be<u32>>(u32(g_player_obj) + 4));
    if (!actor) return;
    auto f = [actor](u32 off) { return f32(*reinterpret_cast<be<f32>*>(actor + off)); };
    engine::Mat4 old;
    std::memcpy(&old, actor + 0x48, sizeof old);
    engine::Mat4 place;
    handler_place(&place, o);
    f32 vx = f(0xd8), vz = f(0xe0);
    f32 len = std::sqrt(vz * vz + (vx * vx + 0.0f));
    bool turn;
    if (len < 0.01f) {
        vx = f(0xf8);
        vz = f(0x100);
        turn = std::sqrt(vz * vz + (vx * vx + 0.0f)) > 2.0f;
    } else {
        turn = len > 2.0f;
    }
    if (turn) {
        const f32 a = math::atan2_xy(vx, vz);
        const f32 b = math::atan2_xy(-f(0x68), -f(0x70));
        engine::mat_rotate_y(&place, b - a);
    }
    std::memcpy(actor + 8, &place, sizeof place);
    vcall<void>(actor, 5, &place);
    if (u32(g_hero_cam) != 0) hero_cam_follow_place(&old, &place);
    handler_camera_select(o, volume);
    orb::handles_clear_kind(1);
    ScriptEntity* pe = script_entity_of(ptr<void>(*reinterpret_cast<be<u32>*>(actor + 4)));
    handler_links_fire(o, pe);
}

// @gow1 000285c8  the player put at a level's start point (the player entity no longer frozen), its
// camera volume (the point's parameter at +0xb0, a string) taken
void player_to_start(const char* level) {
    LevelScriptObj* o = start_point_find(level);
    ScriptEntity* pe = script_entity_of(g_script_entity_lists.player.get());
    pe->flags = u32(pe->flags) & ~u32(kEntityFrozen);   // (a rotate-and-mask)
    ScriptParam& p = reinterpret_cast<ScriptParam*>(o + 1)[1];   // 0xb0
    if (s32(p.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), engine::kScriptString);
    }
    player_place_at(o, ptr<const char>(u32(p.value)));
}

}  // namespace gowc::game
