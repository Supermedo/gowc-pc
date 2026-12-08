// SuperMedo God of War Collection PC - decompiled GOW1: the level script objects (0x15b00-0x15f58, 0x16044-
// 0x182d8, the factories 0x34df4c-0x34e8d0 and the dtors 0x34d8c8-0x34ddb8). A level's script records are
// made into these by the factory of their type (ScriptVariables::handlers, registered in the order of
// game_systems.cpp handlers_init); each type reads its parameters from the record's (index, code offset)
// pairs: a parameter is an expression in the object's code block, or a constant when the expression is
// only a literal.
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gowc/arena.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/game/script_handlers.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

// not decompiled yet: the types' messages (slot 0x10), runs (0x14) and actions (0x18)
extern "C" {
extern gowc::bep<void> g_0053a6b4;   // the object handle table (level_loader.cpp)
}

namespace gowc::game {
void act_level_obj(LevelScriptObj* o, engine::Instance* in, ScriptEntity* e);   // 0x2887c act_level_obj_b.cpp

engine::Mat4* handler_place(engine::Mat4* out, LevelScriptObj* o);   // 0x2779c script_start.cpp

void instance_set_save_mode(engine::Instance* in, s32 mode);   // 0x18808 (script_frame.cpp)
u32 script_instance_remove(engine::Instance* in);              // 0x20438 (script_spawn.cpp)
s32 anim_player_clip(engine::Obj* anim);                         // 0x18d6c (script_frame.cpp)

namespace {

using engine::kScriptBool;
using engine::kScriptFloat;
using engine::kScriptInt;
using engine::kScriptNone;
using engine::kScriptString;

u32 fbits(f32 f) {
    u32 v;
    std::memcpy(&v, &f, 4);
    return v;
}
f32 as_f(u32 v) {
    f32 f;
    std::memcpy(&f, &v, 4);
    return f;
}

// the parameters a type adds after the base ones (+0xa8)
ScriptParam* params(LevelScriptObj* o) { return reinterpret_cast<ScriptParam*>(o + 1); }

void params_clear(LevelScriptObj* o, u32 n) {
    for (u32 i = 0; i < n; ++i) {
        params(o)[i].code = -1;
        params(o)[i].value = 0;
    }
}

}  // namespace

be<s32>& script_param_index() { return g_script_variables.param_index; }
bep<ScriptObj>& script_eval_obj() { return g_script_variables.eval_obj; }

// param_parse 0x15b00, params_begin 0x15f2c, param_read 0x15f58: moved to src/engine/game/script_params.cpp
// (shared with GOW2)

// base_params_read / params_read: moved to src/engine/game/script_params.cpp

// level_script_obj_construct 0x15e78, _enabled 0x26f38, _destruct 0x189f8, _destroy 0x189c8: moved to
// src/engine/game/script_params.cpp (shared with GOW2)

// act_none / run_none / message_none: moved to src/engine/game/script_params.cpp

// @gow1 00018840  the instance kept in its level's record with save mode 1 (an object given: only its own
// instance)
void handler_instance_keep(LevelScriptObj* o, engine::Instance* in) {
    if (o && o->instance.get() != in) return;
    instance_set_save_mode(in, 1);
}

namespace {

// @gow1 0001d8d4  the sound emitter (class 26) of an instance on the trigger's joint started in a mode: the
// instance kept (save mode 1); the actor's own emitter (its first live actor handle's object +0x190) is
// skipped; the first emitter on the joint or on one of its parents, else (as the PS3 code leaves it) the
// instance's last emitter; activated when it is not; its parameter (+0xa8, an int) 0..4: every voice of it
// stops looping and it takes that mode
void act_sound_mode(LevelScriptObj* o, engine::Instance* in, ScriptEntity*) {
    if (!in) return;
    handler_instance_keep(o, in);
    // the actor handle: the first of the instance's handle ring with kind 0
    u32 handle = 0;
    if (u32 ring = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(in) + 0xf4))) {
        for (u32 n = u32(*ptr<be<u32>>(ring)); n != ring; n = u32(*ptr<be<u32>>(n))) {
            const u32 h = *ptr<be<u32>>(n + 8);
            if ((h & 0xe0000000) == 0) {
                handle = h;
                break;
            }
        }
    }
    const engine::Obj* skip = nullptr;
    if ((handle & 0xe0000000) == 0) {
        const u32 e = addr_of(g_0053a6b4.get()) + 8 + (handle & 0x1ff) * 12;
        if (u32(*ptr<be<u32>>(e)) == handle) {
            if (u32 actor = *ptr<be<u32>>(e + 8)) skip = ptr<engine::Obj>(u32(*ptr<be<u32>>(actor + 0x190)));
        }
    }
    const u32 slot = engine::child_slot(26);
    u32 link = addr_of(in->children[slot].get());   // (the first child's sibling link, +0x14)
    if (!link) return;
    engine::Obj* found = nullptr;
    engine::Obj* c = nullptr;
    for (; link; link = u32(*ptr<be<u32>>(link))) {
        c = engine::obj_from_link(ptr<void>(link));
        if (c == skip) continue;
        s16 j = s16(reinterpret_cast<engine::Node*>(c)->joint);
        if (j < 0) continue;
        const u8* joints = ptr<u8>(u32(*ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(in) + 0xfc)) + 0x58)));
        for (; j >= 0; j = s16(*reinterpret_cast<const be<u16>*>(joints + u32(s32(j)) * 16 + 8))) {
            if (s32(u16(o->joint)) == s32(j)) break;
        }
        if (j >= 0) {
            found = c;
            break;
        }
    }
    if (!found) found = c;   // (the last one looked at)
    if (!found) return;
    if (!(u16(found->state) & engine::kObjStateActive)) {
        engine::ObjClass* cls = engine::obj_class_of(found);
        cls->vt->activate(cls, found);
    }
    ScriptParam& mode = params(o)[0];
    if (s32(mode.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        mode.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(mode.code)), kScriptInt);
    }
    const u32 m = mode.value;
    if (m > 4) return;
    engine::c26_obj_stop_all(reinterpret_cast<engine::C26Obj*>(found));
    engine::c26_obj_set_mode(reinterpret_cast<engine::C26Obj*>(found), s32(m));
}

// the entities with an active instance in every active group, each given to f
template <class F>
void each_active_entity(F f) {
    for (s32 i = 0;; ++i) {
        ListHead* groups = script_group_list(i);
        if (!groups) return;
        for (ListHead* n = groups->next.get(); n != groups; n = n->next.get()) {
            auto* g = reinterpret_cast<ScriptGroup*>(n);
            if (!g->owner || !(u16(g->owner->flags) & engine::kObjStateActive)) continue;
            for (ListHead* m = g->entities.next.get(); m != &g->entities; m = m->next.get()) {
                auto* e = reinterpret_cast<ScriptEntity*>(m);
                engine::Instance* in = e->instance.get();
                if (!in || !(u16(in->state) & engine::kObjStateActive)) continue;
                f(e, in);
            }
        }
    }
}

}  // namespace

// @gow1 0001d21c  the instance's child objects of class `cls` switched: mode 1 on (activated), 2 off
// (deactivated), 3 both ways (each to the other state); class 0x11's children only of kind `kind` (their
// +0x48 object's slot 8)
void instance_children_switch(engine::Instance* in, u32 mode, u32 cls, u32 kind) {
    if (mode == 0) return;
    u32 link = addr_of(in->children[engine::child_slot(cls)].get());
    while (link) {
        auto* c = ptr<engine::Obj>(link - 0x14);
        bool take = true;
        if (cls == 0x11) {
            void* k = ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x48)));
            take = engine::vcall<u32>(k, 2) == kind;
        }
        if (take) {
            engine::ObjClass* m = g_006cffd0[u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(c) + 2))].get();
            if ((u16(c->state) & 4) == 0) {
                if (mode == 1 || mode == 3) m->vt->activate(m, c);
            } else if (mode - 2 <= 1) {
                m->vt->deactivate(m, c);
            }
        }
        link = u32(*ptr<be<u32>>(link));
    }
}
namespace {

// @gow1 00018c68  the alpha of the instance's class `cls` children (C13 parts)
void instance_children_alpha(f32 alpha, engine::Instance* in, u32 cls) {
    for (u32 link = addr_of(in->children[engine::child_slot(cls)].get()); link; link = u32(*ptr<be<u32>>(link)))
        engine::c13_part_set_alpha(ptr<engine::C13Part>(link - 0x14), alpha);
}

namespace {

// the parameters of type 0x4d1178 (from +0xa8)
u32 param_value(LevelScriptObj* o, u32 i, u32 kind) {
    ScriptParam& p = reinterpret_cast<ScriptParam*>(o + 1)[i];
    if (s32(p.code) != -1) {
        g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
        p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), kind);
    }
    return u32(p.value);
}

// the anim player's playback speed (+0x3c: negative plays backwards) and its flags word (+0x34)
be<f32>& anim_speed(engine::Obj* a) { return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(a) + 0x3c); }
be<u32>& anim_word_34(engine::Obj* a) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(a) + 0x34); }

// the eval flags a play mode asks for: 4 (mode bit 4), 1 (bit 2), else 2
u32 anim_mode_eval_flags(u32 mode) { return (mode & 4) ? 4u : (mode & 2) ? 1u : 2u; }

// "$name": the anim player of the material "MAT_<name>" (found in the instance's level) on the instance's
// model (class 15), with clip 0; null when there is none
engine::Obj* material_anim_player(engine::Instance* in, const char* name) {
    char buf[0x20];
    std::memset(buf, 0, sizeof buf);
    std::memcpy(buf, "MAT_", 4);   // (the PS3 copies "MAT_" and the string's terminating byte)
    for (const char* p = name; *p; ++p) {
        if (*p != ' ' && *p != '\t') {
            std::strncpy(buf + 4, p, 0x1c);
            break;
        }
    }
    engine::ObjClass* ic = g_006cffd0[engine::kClassInstance].get();
    u8* level = static_cast<u8*>(ic->vt->slot_50(ic, in));
    u8* owner = *reinterpret_cast<bep<u8>*>(level + 0x88);   // C++ object, ObjHdr at +4
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(owner + 4);
    engine::ObjClass* oc = g_006cffd0[engine::obj_class(hdr->id)].get();
    oc->vt->slot_40(oc, hdr);
    void* mat = engine::find_named(buf);
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
    if (!mat) return nullptr;
    void* link = in->children[engine::child_slot(15)].get();
    u8* model = link ? reinterpret_cast<u8*>(engine::obj_from_link(link)) : nullptr;
    // (the PS3 reads the list through a null model as well)
    const u8* list = *reinterpret_cast<const bep<u8>*>(model + 0xd0);
    const s32 count = s32(*reinterpret_cast<const be<s32>*>(list + 4));
    if (count <= 0) return nullptr;
    const auto* items = reinterpret_cast<const bep<u8>*>(reinterpret_cast<const bep<u8>*>(list + 8)->get());
    for (s32 i = 0; i < count; ++i) {
        u8* item = items[i].get();
        if (item == mat) return reinterpret_cast<bep<engine::Obj>*>(item + 0x44)->get();
    }
    return nullptr;
}

// @gow1 00027a0c  an enemy spawned at the handler's place: with an AI1 entry (parameter 4, > 0) a spawn
// record is made on the stack (0x24a70: the site 5, parameters 6 / 7 / 8, the patrol number from a
// "patrol<n>" string 9, else -1) and spawned (0x22848) for the handler's listener id
void act_spawn_enemy(LevelScriptObj* o, engine::Instance*, ScriptEntity*) {
    be<u16> params[8];
    params[0] = u16(param_value(o, 4, engine::kScriptInt));   // 0xc8
    if (s16(u16(params[0])) <= 0) return;
    params[3] = u16(param_value(o, 7, engine::kScriptInt));   // 0xe0
    params[1] = u16(param_value(o, 5, engine::kScriptInt));   // 0xd0
    params[2] = u16(param_value(o, 6, engine::kScriptInt));   // 0xd8
    params[4] = u16(param_value(o, 8, engine::kScriptInt));   // 0xe8
    params[5] = 0xffff;
    const char* patrol = ptr<const char>(param_value(o, 9, engine::kScriptString));   // 0xf0
    if (patrol && sdk::strnicmp(patrol, "patrol", 6) == 0) params[5] = u16(std::strtoul(patrol + 6, nullptr, 10));
    params[6] = 0xffff;
    u8* last = reinterpret_cast<u8*>(&params[7]);
    last[0] = 1;
    last[1] = 0;   // (left as it was on the PS3 stack)
    const u16 handler = o->id;
    engine::Mat4 place;
    handler_place(&place, o);
    SavedSpawn rec;
    saved_spawn_construct(&rec, handler, &place, params, u16(script_listener_id(reinterpret_cast<ScriptObj*>(o))));
    saved_spawn_respawn(&rec, o, nullptr, nullptr);
    rec.vt = &g_saved_spawn_vt;
    rec.vt = &g_saved_obj_vt;   // (the inlined destructor)
}

// @gow1 00025adc  an animation clip played on the instance's anim player (class 3): the clip parameter
// (+0xa8, a string) is "!<index>", "$<material>" (the material's own player, clip 0) or a clip name
// (hashed); empty: the player rewound and stopped. The mode (+0xb0): 0x10 deactivates the player, 0x11 only
// activates it, 0x12 seeks to the time (+0xc0) and stops; otherwise the clip is started (kept when it runs
// already in the same direction and mode bit 8 is set) at the speed (+0xb8; bit 1 backwards, from the end
// when the time is 0 or less), bit 8 keeping the position, bits 2 / 4 the eval flags 1 / 4 (else 2)
void act_anim_clip(LevelScriptObj* o, engine::Instance* in, ScriptEntity*) {
    if (!in) return;
    handler_instance_keep(o, in);
    engine::Obj* anim = nullptr;
    if (void* link = in->children[engine::child_slot(3)].get()) {
        anim = engine::obj_from_link(link);
        if (anim) anim_word_34(anim) = u32(anim_word_34(anim)) & ~2u;
    }
    const char* name = ptr<const char>(param_value(o, 0, engine::kScriptString));   // 0xa8
    if (!name || name[0] == 0) {
        if (anim) {
            engine::anim_player_seek(anim, 0.0f);
            anim_speed(anim) = 0.0f;
        }
        return;
    }
    s32 target = -1;   // the clip by index
    if (name[0] == '!') {
        target = s16(std::strtol(name + 1, nullptr, 10));
    } else if (name[0] == '$') {
        anim = material_anim_player(in, name + 1);
        target = 0;
    }
    if (!anim) return;
    const u8* def = reinterpret_cast<const u8*>(anim->def.get());
    auto word = [](const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); };
    const u32 banks = *reinterpret_cast<const be<u16>*>(def + 0x12);
    s32 clip = -1;
    s32 index = 0;   // the clips counted over the banks
    for (u32 b = 0; b < banks && clip < 0; ++b) {
        const u8* bank = def + word(def, 0x18 + 4 * b);
        const u32 n = word(bank, 0xc);
        for (u32 k = 0; k < n; ++k, ++index) {
            if (target == index) {
                clip = target;
                break;
            }
            const u8* c = bank + word(bank, 0x30 + 4 * k);
            if (word(c, 0x28) == engine::name_hash(name, 0)) {
                clip = index;
                break;
            }
        }
    }
    static const bool animlog = std::getenv("GOWC_EVLOG") != nullptr;   // port debug aid
    if (animlog) std::fprintf(stderr, "animclip inst %08x name %s clip %d anim %08x state %x\n", addr_of(in), name, clip,
                              addr_of(anim), u32(u16(anim->state)));
    if (clip < 0) return;

    const u32 mode = param_value(o, 1, engine::kScriptInt);   // 0xb0
    engine::ObjClass* ac = engine::obj_class_of(anim);
    if (mode == 0x10) {
        if (u16(anim->state) & 4) ac->vt->deactivate(ac, anim);
        return;
    }
    if (!(u16(anim->state) & 4)) ac->vt->activate(ac, anim);
    if (mode == 0x11) return;
    const bool running = anim_player_clip(anim) == clip &&
                         (engine::anim_player_flags(anim) & 7) == anim_mode_eval_flags(mode) && (mode & 8);
    if (!running) {
        if (engine::anim_player_flags(anim) & 0x108) engine::anim_play_clip(anim, u32(clip), nullptr, 0, 1, 0);
        bep<engine::Obj> started[0x80];
        const u32 n = engine::anim_play_clip(anim, u32(clip), started, 0x80, 1, 0);
        for (u32 i = 0; i < n; ++i) {
            if (engine::Obj* s = started[i].get()) engine::vcall<void>(s, 7);
        }
    }
    const u32 tw = param_value(o, 3, engine::kScriptFloat);   // 0xc0
    f32 time;
    std::memcpy(&time, &tw, 4);
    if (mode == 0x12) {
        engine::anim_player_seek(anim, time);
        anim_speed(anim) = 0.0f;
        return;
    }
    const u32 sw = param_value(o, 2, engine::kScriptFloat);   // 0xb8
    f32 speed;
    std::memcpy(&speed, &sw, 4);
    anim_speed(anim) = (mode & 1) ? -speed : speed;
    if (!(mode & 8)) {
        if ((mode & 1) && time <= 0.0f) time = engine::anim_player_length(anim);
        engine::anim_player_seek(anim, time);
    }
    engine::anim_player_clear_eval_flags(anim, 7);
    engine::anim_player_set_eval_flags(anim, anim_mode_eval_flags(mode));
    if (animlog) std::fprintf(stderr, "animclip   mode %x speed %.2f time %.2f len %.2f\n", mode, speed, time, engine::anim_player_length(anim));
}

}  // namespace

void run_d590(LevelScriptObj* o, ScriptEntity* e);

// @gow1 0001eaac  type 0x4d1150's run: picking mode 5 queues its event (+0xa8, int) with two values
// (+0xb0, +0xb8) for the scripts; the other modes run as every trigger does
void run_event(LevelScriptObj* o, ScriptEntity* e) {
    if (s16(u16(o->rec_4c)) != 5) {
        run_d590(o, e);
        return;
    }
    const u32 event = param_value(o, 0, engine::kScriptInt);
    const u32 arg = param_value(o, 1, engine::kScriptInt);
    const u32 a = param_value(o, 2, engine::kScriptInt);
    script_event_queue(event, arg, a, 0);
}

// @gow1 000205fc  type 0x4d1150's act: a message to the instance (class 21 post): its type (+0xa8), two
// values (+0xb0, +0xb8), this object and its own instance. Type 0x3f0 on a script instance with no class
// 23 children removes it at once instead.
void act_message(LevelScriptObj* o, engine::Instance* in, ScriptEntity*) {
    if (!in) return;
    const u32 type = param_value(o, 0, engine::kScriptInt);
    const u32 a = param_value(o, 1, engine::kScriptInt);
    const u32 b = param_value(o, 2, engine::kScriptInt);
    {   // TEMP s71 (GOWC_EVLOG): the messages scripts send
        static const bool lg = std::getenv("GOWC_EVLOG") != nullptr;
        if (lg)
            std::fprintf(stderr, "s71msg %s type %x a %d b %d to %08x\n", o->name ? o->name.get() : "-", type, s32(a),
                         s32(b), addr_of(in));
    }
    if (type == 0x3f0 &&!in->children[engine::child_slot(0x17)] &&
        engine::instance_get_callback(in, nullptr) == script_instance_callback) {
        script_instance_remove(in);
        return;
    }
    struct {
        be<u16> type;          // 0x00
        u8 _02[2];
        be<u32> a;             // 0x04
        be<u32> b;             // 0x08
        bep<LevelScriptObj> from;   // 0x0c
        bep<engine::Instance> from_instance;   // 0x10
    } msg;
    msg.type = u16(type);
    msg.a = a;
    msg.b = b;
    msg.from = o;
    msg.from_instance = o->instance.get();
    engine::message_post(g_006cffd0[21].get(), in, &msg);
}

// @gow1 00023ebc  the "parts" act (type 0x4d1178): the instance's child objects by class switched on/off
// (each parameter a mode: 1 on, 2 off, 3 toggle), the C13 parts' alpha, and the trigger joint's model flag
void act_parts(LevelScriptObj* o, engine::Instance* in, ScriptEntity*) {
    if (!in) return;
    handler_instance_keep(o, in);
    u32 m = param_value(o, 0, engine::kScriptInt);   // 0xa8
    instance_children_switch(in, m, 0x1c, 0);
    instance_children_switch(in, m, 0xf, 0);
    instance_children_switch(in, param_value(o, 1, engine::kScriptInt), 0x1e, 0);   // 0xb0
    instance_children_switch(in, param_value(o, 2, engine::kScriptInt), 0x27, 0);   // 0xb8
    instance_children_switch(in, param_value(o, 3, engine::kScriptInt), 0x11, 0);   // 0xc0
    instance_children_switch(in, param_value(o, 4, engine::kScriptInt), 0x11, 1);   // 0xc8
    instance_children_switch(in, param_value(o, 5, engine::kScriptInt), 0x11, 3);   // 0xd0
    instance_children_switch(in, param_value(o, 6, engine::kScriptInt), 0x11, 2);   // 0xd8
    instance_children_switch(in, param_value(o, 7, engine::kScriptInt), 0x1a, 0);   // 0xe0
    m = param_value(o, 9, engine::kScriptInt);   // 0xf0
    instance_children_switch(in, m, 0x17, 0);
    instance_children_switch(in, m, 4, 0);
    const u32 a = param_value(o, 8, engine::kScriptFloat);   // 0xe8
    f32 alpha;
    std::memcpy(&alpha, &a, 4);
    instance_children_alpha(alpha, in, 0x1c);
    instance_children_alpha(alpha, in, 0xf);
    instance_children_alpha(alpha, in, 0x27);
    const u32 j = param_value(o, 10, engine::kScriptInt);   // 0xf8 the joint's flag: 1 on, 2 off, 3 toggle
    if (j == 0) return;
    engine::Model* md = in->model.get();
    be<u32>* flags = md->joint_flags.get();
    if (!flags) return;
    be<u32>& w = flags[u16(o->joint)];
    if (j == 3) w = u32(w) == 0 ? 1u : 0u;
    else w = j == 1 ? 1u : 0u;
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    in->model->stamp = 0;
}

// @gow1 0001d590  the trigger's run: its action by how it picks entities (+0x4a): 1 on its own instance
// (no entity), 2 on the entity that fired it (with an instance and the listened id), 3 on every active
// entity with the id, 4 on those that also name it
// @gow1 0001d8c8 @gow1 0001d8cc @gow1 0001d8d0
void run_d590(LevelScriptObj* o, ScriptEntity* e) {
    switch (u16(o->rec_4c)) {
    case 1:
        o->vt->act(o, o->instance.get(), nullptr);
        return;
    case 2: {
        if (!e || !e->instance) return;
        const u32 id = script_listener_id(reinterpret_cast<ScriptObj*>(o));
        if (id != 0 && u16(e->id) != id) return;
        o->vt->act(o, e->instance.get(), e);
        return;
    }
    case 3: {
        const u32 id = script_listener_id(reinterpret_cast<ScriptObj*>(o));
        each_active_entity([&](ScriptEntity* x, engine::Instance* in) {
            if (id == 0 || u16(x->id) == id) o->vt->act(o, in, x);
        });
        return;
    }
    case 4: {
        const u32 id = script_listener_id(reinterpret_cast<ScriptObj*>(o));
        each_active_entity([&](ScriptEntity* x, engine::Instance* in) {
            if (entity_names_handler(x, o) && (id == 0 || u16(x->id) == id)) o->vt->act(o, in, x);
        });
        return;
    }
    default:
        return;
    }
}
// run_act 0x1848c: moved to src/engine/game/script_params.cpp
// @gow1 00023ea8 @gow1 00023eac @gow1 00023eb0 @gow1 00023eb4 @gow1 00023eb8
void run_23dec(LevelScriptObj* o, ScriptEntity* e) { handler_links_fire(o, e); }

// the types' parameter reads (slot 0x0c); `w` holds `n` (index, code offset) pairs

// init_d1038 0x16044, init_d1060 0x162f0, init_d1088 0x16360: moved to src/engine/game/script_params.cpp
// a type with a counter after its parameters
struct LevelScriptCounted10 : LevelScriptObj {
    ScriptParam p[10];   // 0xa8
    be<u32> count;       // 0xf8 (0x26fa4)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(LevelScriptCounted10, count, 0xf8);
#pragma clang diagnostic pop
struct LevelScriptCounted11 : LevelScriptObj {
    ScriptParam p[11];   // 0xa8
    be<u32> count;       // 0x100
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(LevelScriptCounted11, count, 0x100);
#pragma clang diagnostic pop

// @gow1 000169e8
void init_d10d8(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params_read(o, 0, 2, 0, kScriptString, w, n);
    params(o)[2] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // the scale: 1.0 by default (lis r5, 0x3f80)
    params_read(o, 3, 3, 0xffffffff, kScriptInt, w, n);
    params_read(o, 6, 2, 0, kScriptInt, w, n);
    params_read(o, 8, 2, 0, kScriptBool, w, n);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
    params(o)[10] = param_read(o, 0, w, n, kScriptBool);
    static_cast<LevelScriptCounted11*>(o)->count = 0;
}

// @gow1 00016d6c
void init_d1100(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 0, w, n, kScriptInt);
    params(o)[1] = param_read(o, 0xffffffff, w, n, kScriptInt);
    params_read(o, 2, 2, 0, kScriptBool, w, n);
    params_read(o, 4, 3, 0, kScriptInt, w, n);
    params(o)[7] = param_read(o, 0xffffffff, w, n, kScriptInt);
    params(o)[8] = param_read(o, 0, w, n, kScriptInt);
    params(o)[9] = param_read(o, 0, w, n, kScriptString);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

// init_d1128 0x170cc, init_d1150 0x171a8: moved to src/engine/game/script_params.cpp (shared with GOW2)

// @gow1 000173b8
void init_d1178(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params_read(o, 0, 8, 0, kScriptInt, w, n);
    params(o)[8] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // 1.0
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
    params_read(o, 9, 2, 0, kScriptInt, w, n);
}

// @gow1 00017728
void init_d11a0(LevelScriptObj* o, const be<u16>* w, u32 n) {
    params_begin(o);
    params(o)[0] = param_read(o, 0, w, n, kScriptString);
    params(o)[1] = param_read(o, 0, w, n, kScriptInt);
    params(o)[2] = param_read(o, 0x3f800000, w, n, kScriptFloat);   // 1.0
    params(o)[3] = param_read(o, 0, w, n, kScriptFloat);
    params(o)[4] = param_read(o, 0x41200000, w, n, kScriptFloat);   // 10.0
    params(o)[5] = param_read(o, 0x42c80000, w, n, kScriptFloat);   // 100.0
    params(o)[6] = param_read(o, 0, w, n, kScriptInt);
    base_params_read(o, w, n);
    o->base[5] = param_read(o, 0, w, n, kScriptInt);
}

// init_d11c8 0x179e8, init_base 0x17e34: moved to src/engine/game/script_params.cpp (shared with GOW2)

// enabled_counted 0x26fa4: moved to src/engine/game/script_params.cpp (shared with GOW2)

// the base's init is the pure virtual call (0x341a70, tagged in sound/event_queue.cpp)
void init_pure(LevelScriptObj*, const be<u16>*, u32) { fatal("pure virtual call (level script object init)"); }
#define LSO_VT(init, msg, run, act) \
    {level_script_obj_enabled, level_script_obj_destruct, level_script_obj_destroy, init, msg, run, act, nullptr, nullptr, nullptr}

}  // namespace

const LevelScriptObjVt g_level_script_obj_vt = {   // @gow1 004d1010 @gow2-twin 00511038
    level_script_obj_enabled, level_script_obj_destruct, level_script_obj_destroy, init_pure, message_none,
    run_none, act_none, nullptr, nullptr, nullptr,
};

namespace {
const LevelScriptObjVt k_vt_d1038 = LSO_VT(init_d1038, trigger_message, run_d590, act_sound_mode);   // @gow1 004d1038
const LevelScriptObjVt k_vt_d1060 = LSO_VT(init_d1060, message_none, run_none, act_none);     // @gow1 004d1060
const LevelScriptObjVt k_vt_d1088 = LSO_VT(init_d1088, level_data_message, run_none, act_none);      // @gow1 004d1088
const LevelScriptObjVt k_vt_d10b0 = LSO_VT(init_d1088, global_data_message, run_none, act_none);      // @gow1 004d10b0
const LevelScriptObjVt k_vt_d10d8 = LSO_VT(init_d10d8, trigger_message_counted11, run_act, act_level_obj);   // @gow1 004d10d8
const LevelScriptObjVt k_vt_d1100 = {   // @gow1 004d1100
    enabled_counted, level_script_obj_destruct, level_script_obj_destroy, init_d1100, trigger_message_counted, run_act,
    act_spawn_enemy, nullptr, nullptr, nullptr,
};
const LevelScriptObjVt k_vt_d1128 = LSO_VT(init_d1128, polled_message, run_none, act_none);      // @gow1 004d1128
const LevelScriptObjVt k_vt_d1150 = LSO_VT(init_d1150, trigger_message, run_event, act_message);   // @gow1 004d1150
const LevelScriptObjVt k_vt_d1178 = LSO_VT(init_d1178, trigger_message, run_d590, act_parts);   // @gow1 004d1178
const LevelScriptObjVt k_vt_d11a0 = LSO_VT(init_d11a0, message_none, run_none, act_none);     // @gow1 004d11a0
const LevelScriptObjVt k_vt_d11c8 = LSO_VT(init_d11c8, trigger_message_e7c, run_d590, act_anim_clip);   // @gow1 004d11c8
const LevelScriptObjVt k_vt_d11f0 = LSO_VT(init_d1150, trigger_message_flow, run_23dec, act_none);     // @gow1 004d11f0
const LevelScriptObjVt k_vt_d1218 = LSO_VT(init_base, trigger_message_on6, run_23dec, act_none);      // @gow1 004d1218
const LevelScriptObjVt k_vt_d1240 = LSO_VT(init_base, trigger_message_on1, run_23dec, act_none);      // @gow1 004d1240
const LevelScriptObjVt k_vt_d1268 = LSO_VT(init_base, trigger_message_on4, run_23dec, act_none);      // @gow1 004d1268
const LevelScriptObjVt k_vt_d1290 = LSO_VT(init_base, trigger_message_on2, run_23dec, act_none);      // @gow1 004d1290

// one of a type: `size` bytes from the current heap, the base made, `extra` parameters cleared
LevelScriptObj* make(u32 size, const LevelScriptObjVt* vt, u32 extra) {
    auto* o = static_cast<LevelScriptObj*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    level_script_obj_construct(o);
    o->vt = vt;
    params_clear(o, extra);
    return o;
}

}  // namespace

// the factories (ScriptVariables::handlers, in handlers_init's order)
// @gow1 0034e088
LevelScriptObj* level_script_make_d1290() { return make(0xa8, &k_vt_d1290, 0); }
// @gow1 0034e024
LevelScriptObj* level_script_make_d1268() { return make(0xa8, &k_vt_d1268, 0); }
// @gow1 0034dfc0
LevelScriptObj* level_script_make_d1240() { return make(0xa8, &k_vt_d1240, 0); }
// @gow1 0034df4c
LevelScriptObj* level_script_make_d1218() { return make(0xa8, &k_vt_d1218, 0); }
// @gow1 0034e8d0
LevelScriptObj* level_script_make_d11f0() { return make(0xc0, &k_vt_d11f0, 3); }
// @gow1 0034e834
LevelScriptObj* level_script_make_d11c8() { return make(0xc8, &k_vt_d11c8, 4); }
// @gow1 0034e774
LevelScriptObj* level_script_make_d11a0() { return make(0xe0, &k_vt_d11a0, 7); }
// @gow1 0034e664
LevelScriptObj* level_script_make_d1178() { return make(0x100, &k_vt_d1178, 11); }
// @gow1 0034e5d4
LevelScriptObj* level_script_make_d1150() { return make(0xc0, &k_vt_d1150, 3); }
// @gow1 0034e550
LevelScriptObj* level_script_make_d1128() { return make(0xb8, &k_vt_d1128, 2); }
// @gow1 0034e454  The PS3 code leaves the count (+0xf8) and the drop count (+0xfc) as the heap gives them; on
// the PS3 that memory must read 0 (or less), since the Hydra's creators (limit 1) fire there. The port's heap
// hands back reused memory, and a leftover pointer there blocked bossCreator / baby1Creator / baby2Creator
// at random (count 377877440, so a side head or the boss never spawned). Port fix: both start at 0.
LevelScriptObj* level_script_make_d1100() {
    LevelScriptObj* o = make(0x100, &k_vt_d1100, 10);
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xf8) = 0u;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xfc) = 0u;
    return o;
}
// @gow1 0034e344
LevelScriptObj* level_script_make_d10d8() { return make(0x104, &k_vt_d10d8, 11); }
// @gow1 0034e2a4
LevelScriptObj* level_script_make_d10b0() { return make(0x130, &k_vt_d10b0, 17); }
// @gow1 0034e204
LevelScriptObj* level_script_make_d1088() { return make(0x130, &k_vt_d1088, 17); }
// @gow1 0034e1a0  the default type (its records are entities: SCR_Entities makes no object for them)
LevelScriptObj* level_script_make_d1060() { return make(0xa8, &k_vt_d1060, 0); }
// @gow1 0034e0ec
LevelScriptObj* level_script_make_d1038() { return make(0xd8, &k_vt_d1038, 6); }

}  // namespace gowc::game
