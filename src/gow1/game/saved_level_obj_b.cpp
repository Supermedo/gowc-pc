// SuperMedo God of War Collection PC - decompiled GOW1: a level object record's instance made again (slot 0x18
// of the kind 7 saved object, vtable 0x4d2c40) when its level comes back.
#include "gow1/game/saved_level_obj.h"

#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame step
}

namespace gowc::game {

using engine::Instance;
using engine::Obj;
using engine::ObjClass;
using engine::ObjHdr;

namespace {
ObjClass* class_of(ObjHdr* o) { return engine::obj_class_of(o); }

// the object a child link of an instance points into (0: none)
Obj* child_obj(Instance* in, u32 cls) {
    const u32 link = addr_of(in->children[engine::child_slot(cls)].get());
    if (!link) return nullptr;
    return ptr<Obj>(link - 0x14);
}
}  // namespace

// @gow1 00022290  the record's instance made again by the handler `level`: its definition (by name hash) in that
// handler's instance level, placed, with the behaviours it kept ("PushPull" / "Breakable" / "IO_CSM" with their
// two words, "SavePoint" with its state). Asked for the id: none for the spawn (the record's id is handed back);
// else the record's id, a frozen entity when that is 0. Asked for the joint: the class 15 child's root joint,
// else the model's. Its animation clip restarted (with the scripts' clip-done hook on the longest one when the
// scripts started it) and put back to its time, rate and flags, the player activated; an instance with no
// behaviours gets _f8 -1 and its class 15 part fully shown. Null when the definition is not loaded.
Instance* saved_level_obj_respawn(SavedObj* so, void* level, be<u16>* joint, be<u16>* id) {
    auto* o = static_cast<SavedLevelObj*>(so);
    // the behaviours' data words, as the PS3 lays them out on its stack (sp+0x80)
    struct {
        be<s32> breakable;               // 0x80
        be<s32> save_point;              // 0x84
        be<s32> push_pull, push_state;   // 0x88
        be<s32> io_csm, io_state;        // 0x90
    } words;
    SpawnBehaviour behaviours[4];
    s32 count = 0;
    if (s16(o->push_pull) >= 0) {
        words.push_pull = s32(s16(o->push_pull));
        words.push_state = s32(s16(o->state));
        behaviours[count].name = "PushPull";
        behaviours[count].data = &words.push_pull;
        ++count;
    }
    if (s16(o->breakable) >= 0) {
        words.breakable = s32(s16(o->breakable));
        behaviours[count].name = "Breakable";
        behaviours[count].data = &words.breakable;
        ++count;
    }
    if (s16(o->io_csm) >= 0) {
        words.io_csm = s32(s16(o->io_csm));
        words.io_state = s32(s16(o->state));
        behaviours[count].name = "IO_CSM";
        behaviours[count].data = &words.io_csm;
        ++count;
    }
    if (o->save_point) {
        words.save_point = s32(s16(o->state));
        behaviours[count].name = "SavePoint";
        behaviours[count].data = &words.save_point;
        ++count;
    }

    // the handler's instance level and its world level entered around the lookup
    ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
    Instance* spawner_in = *reinterpret_cast<bep<Instance>*>(static_cast<u8*>(level) + 0x58);
    auto* il = static_cast<u8*>(c1->vt->slot_50(c1, spawner_in));
    u8* owner = reinterpret_cast<bep<u8>*>(il + 0x88)->get();
    auto* hdr = reinterpret_cast<ObjHdr*>(owner + 4);
    ObjClass* oc = class_of(hdr);
    oc->vt->slot_40(oc, hdr);
    const void* def = engine::find_hashed(o->name_hash);
    ObjClass* world = g_006cffd0[27].get();
    world->vt->slot_44(world);
    if (!def) return nullptr;

    engine::Mat4 xform;
    u32 eid = 0;
    s32 frozen = 0;
    if (!id) {
        frozen = u16(o->entity_id) == 0;
        eid = u16(o->entity_id);
    }
    place_unpack(o->pos[0], o->pos[1], o->pos[2], &xform, o->scale, o->quat[0], o->quat[1], o->quat[2], o->quat[3]);
    Instance* in = script_spawn(level, &xform, o->name_hash, 0, eid, frozen, count, behaviours);
    if (!in) return nullptr;
    if (joint) {
        const u32 link = addr_of(in->children[engine::child_slot(15)].get());
        if (link && link != 0x14) {
            const u32 draw = u32(*ptr<be<u32>>(link - 0x14 + 0xe8));
            *joint = u16(u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(draw)) + 0x34)));
        } else {
            *joint = u16(in->model->root_joint);
        }
    }
    if (id) *id = u16(o->entity_id);

    if (s16(o->clip) >= 0) {
        if (Obj* anim = child_obj(in, engine::kClassAnim)) {
            bep<Obj> started[0x80];
            const u32 n = engine::anim_play_clip(anim, u32(s32(s16(o->clip))), started, 0x80, 1, 0);
            if (n != 0) {
                Obj* longest = nullptr;
                f32 most = 0.0f;
                for (u32 i = 0; i < n; ++i) {
                    Obj* e = started[i].get();
                    if (!e) continue;
                    if (u32(o->anim_flags) != 0xffffffffu) engine::vcall<void>(e, 7);
                    if (!o->script_anim) continue;
                    f32 len = 0.0f;
                    const u32 clip = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(e) + 0x3c));
                    if (clip) len = *ptr<be<f32>>(clip + 0x1c);
                    if (!(len <= most)) {
                        most = len;
                        longest = e;
                    }
                }
                // the scripts hear when that clip is done: its starter is the script entity lists' owner
                // (0x22738: 0x535340 + 0x4208 = 0x539548, g_script_entity_lists +0xac, vtable 0x4d12d0).
                // s89: was addr_of(&g_script_variables) + 0x4208, past that global's end (0x415c bytes)
                if (longest)
                    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(longest) + 0x44) =
                        addr_of(&g_script_entity_lists.owner_vt);
            }
            if (u32(o->anim_flags) != 0xffffffffu) {
                auto& rate = *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c);
                engine::anim_player_seek(anim, f32(o->anim_time) - f32(rate) * f32(g_0052b750));
                rate = o->anim_rate;
                engine::anim_player_clear_eval_flags(anim, 7);
                engine::anim_player_set_eval_flags(anim, o->anim_flags);
                engine::anim_player_update(anim);
            }
            if (!(u16(anim->state) & engine::kObjStateActive)) {
                ObjClass* ac = class_of(anim);
                ac->vt->activate(ac, anim);
            }
        }
    }

    if (count == 0) {
        in->_f8 = -1;
        if (Obj* part = child_obj(in, 15)) engine::c13_part_set_alpha(reinterpret_cast<engine::C13Part*>(part), 1.0f);
    }
    return in;
}

}  // namespace gowc::game
