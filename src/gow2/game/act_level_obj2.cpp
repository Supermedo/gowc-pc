// SuperMedo God of War Collection PC - decompiled GOW2: the action (slot 0x18) of the level script handler type
// 0x511100 (script_handlers2.cpp): a level object made at the handler's place, through a level object record on
// the stack and its respawn (GOW1: src/gow1/game/act_level_obj_b.cpp). What GOW2 changed:
// - the parameters sit 8 bytes lower (from +0xa0) and the count at +0xf8;
// - the record (0x40 bytes, table 0x512230) keeps a name hash of its own (+0x10, from the "behaviour" parameter),
//   the animation time and rate from two parameters, and one behaviour kind byte (+0x3c: 1 "BRK_", 2 "IO_",
//   3 "CSM_") in place of GOW1's three behaviour words;
// - the handler's place reads its matrix at +4 and its joint at +0x44.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/saved_level_obj.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::be<gowc::u32> g_00572178;   // the object whose code runs (GOW1 ScriptVariables::eval_obj)
extern gowc::u8 g_0058cabc[];   // the visited records (0x7c bytes each; +0x78 their level; not 16-aligned, so no size)
extern gowc::u8 g_0057524c[];             // SCR_Entities' lists (+0x58 the scripts' anim starter, 0x5752a4)
extern gowc::u8 g_005751c0[];             // (0x570588 +0x4c38) +4 the current listener id (the first of the ids table)
extern gowc::be<gowc::u32> g_007eec74[];   // the child-list slot of each class
extern gowc::be<gowc::u32> g_00575200[15]; // the entity pools: [12] the level object records, [13] the spawn records
extern gowc::be<gowc::u32> g_00576644;     // the current save slot record (+0x1c bit 4: in use, +0x14 its zone level)
}

namespace gowc::engine {
u32 name_hash_or0(const char* name);   // (named_find.cpp) 0 for a null name
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384 (model2.cpp)
void anim_player_seek2(void* anim, f32 time);   // 0x20e36c (class3_track2.cpp)
void anim_player_update2(Obj* anim);            // 0x20e67c (class3_track2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);       // 0x24be88 (class3_track2.cpp)
void* find_named(const char* name);    // 0x2b27b4 (gow1/engine/class_loader.cpp)
void* find_named_hash2(u32 hash, u8* level);       // 0x232f44 (named_find.cpp)
void* find_named2(const char* name, u8* level);    // 0x23301c (named_find.cpp)
s32 instance_cache_free_named2(const char* name);  // 0x24dd14 (instance2.cpp)

// @gow2 00224d10  (GOW1 anim_record_find_group, which takes the hash) an animation record's group named `name`
// (groups: count u16 +0x12, self-relative offsets from +0x18; a group's name hash at +0x2c); null if none
u8* anim_record_group2(u8* record, const char* name) {
    const u32 hash = name_hash(name, 0);
    const u32 r = addr_of(record);
    for (u32 k = 0; k < u16(*ptr<be<u16>>(r + 0x12)); ++k) {
        u8* g = ptr<u8>(r + u32(*ptr<be<u32>>(r + 0x18 + 4 * k)));
        if (u32(*reinterpret_cast<be<u32>*>(g + 0x2c)) == hash) return g;
    }
    return nullptr;
}
}  // namespace gowc::engine

namespace gowc::game {

void place_pack(const engine::Mat4* m, be<f32>* x, be<f32>* y, be<f32>* z, be<u16>* scale, s8* qx, s8* qy,
                s8* qz, s8* qw);   // 0x2334c (src/engine/game/place_pack.cpp)
void saved_spawn_dtor(SavedObj* o);              // 0x3a7134 (gow1/game/script_spawn.cpp)
u32 saved_level_obj_kind(SavedObj*);             // 0x3a701c
u32 saved_spawn_data_offset(SavedObj*);          // 0xf411c
u32 saved_level_obj_data_size(SavedObj*);        // 0x3a7024
engine::Mat4* place_unpack(f32 x, f32 y, f32 z, engine::Mat4* out, u16 scale, s8 bx, s8 by, s8 bz, s8 bw);   // 0x23188
engine::Instance* script_spawn2(void* spawner, const engine::Mat4* xform, u32 hash, u32 id, s32 make_entity,
                                s32 behaviour_count, const SpawnBehaviour* behaviours, u32 level, s32 in_zone);   // 0x26304
u8* visited_record_of2(u32 level);                       // 0xf4648 (script_spawn2.cpp)
void c13_part_set_alpha2(engine::C13Part* o, f32 alpha); // 0x27c620 (creature2.cpp)
void saved_obj_save2(SavedObj* o);                       // 0x39bb30 (save_stream2.cpp)
void saved_obj_load2(SavedObj* o);                       // 0x39ba8c (save_stream2.cpp)
void saved_level_obj_destroy2(SavedObj* o);
void entity_pool12_free2(void* p);   // 0x18834 (entity_pools2.cpp)
void entity_pool13_free2(void* p);   // 0x18864 (entity_pools2.cpp)
void* saved_level_obj_level_find2(SavedObj* o, void* level);
engine::Instance* saved_level_obj_respawn2(SavedObj* so, void* level, be<u16>* joint, be<u16>* id);

namespace {
using VFn = void (*)();
#define R(f) reinterpret_cast<VFn>(f)
// the level object record's table (0x512230)
const VFn k_saved_level_obj_vt2[] = {
    R(saved_spawn_dtor), R(saved_level_obj_destroy2), R(saved_level_obj_kind), R(saved_spawn_data_offset),
    R(saved_level_obj_data_size), R(saved_level_obj_level_find2), R(saved_level_obj_respawn2), R(saved_obj_save2),
    R(saved_obj_load2), nullptr, nullptr, nullptr};
#undef R

template <class T> T& at(void* p, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + off); }

// a parameter (its code at `off`, -1: none; the value kept 4 bytes on) evaluated as `kind`
u32 param(u8* o, u32 off, u32 kind) {
    if (at<be<s32>>(o, off) != -1) {
        g_00572178 = addr_of(o);
        auto* code = &at<be<u32>>(o, 0x60);
        at<be<u32>>(o, off + 4) = engine::script_eval(code, u32(*code) + u32(at<be<s32>>(o, off)), kind);
    }
    return at<be<u32>>(o, off + 4);
}
const char* str(u32 a) { return a ? ptr<const char>(a) : nullptr; }

char g_go_name2[0x80] = "go";   // 0x5433a8
}  // namespace

// @gow2 00017f94  (GOW1 go_name) an instance definition's name: "go" put before it unless it starts so
const char* go_name2(const char* name) {
    if (name && sdk::strnicmp(name, g_go_name2, 2) != 0) {
        std::strcpy(g_go_name2 + 2, name);
        return g_go_name2;
    }
    return name;
}

// @gow2 00019bd4  (GOW1 find_named_anim_record) the first animation record (class 3) in the lists of the objects
// named `name`: the named entry and the ones chained after it at +0x6c, up to one whose kind (+0 bits 16..27) is 1
u8* find_named_anim_record2(const char* name) {
    for (u8* e = static_cast<u8*>(engine::find_named(name)); e != nullptr;) {
        const u32 head = at<be<u32>>(e, 4);
        if (head != 0) {
            for (u32 n = *ptr<be<u32>>(head); n != head; n = *ptr<be<u32>>(n)) {
                const u32 obj = *ptr<be<u32>>(n + 8);
                if (u16(*ptr<be<u16>>(obj + 2)) == 3) return ptr<u8>(obj);
            }
        }
        if (((u32(at<be<u32>>(e, 0)) >> 16) & 0xfff) == 1) break;
        e = ptr<u8>(u32(at<be<u32>>(e, 0x6c)));
    }
    return nullptr;
}

namespace {
// an animation group's index (group +4 = its first index) of the entry whose name hash (+0x20; entries at
// group + word[0x34 + 4*i], count +0xc) is `hash`; -1 if none
s32 group_index(u8* g, u32 hash) {
    const u32 n = at<be<u32>>(g, 0xc);
    for (u32 i = 0; i < n; ++i)
        if (u32(at<be<u32>>(g + u32(at<be<u32>>(g, 0x34 + 4 * i)), 0x20)) == hash) return s32(i + u32(at<be<u32>>(g, 4)));
    return -1;
}
}  // namespace

// @gow2 00019c8c  (GOW1 anim_record_index_of) an animation's index in an animation record by name ("!n": the
// number n): first in the group named after obj's definition (obj +0x34 -> +0x38), then in every group of the
// record; -1 if none, or if record / name is null or the name empty
s32 anim_record_index_of2(u8* record, const char* name, u8* obj) {
    if (record == nullptr || name == nullptr || name[0] == 0) return -1;
    if (name[0] == '!') {
        char* end;
        return s32(std::strtol(name + 1, &end, 10));
    }
    const u32 hash = engine::name_hash(name, 0);
    if (obj != nullptr) {
        u8* g = engine::anim_record_group2(record, ptr<const char>(u32(at<be<u32>>(obj, 0x34)) + 0x38));
        if (g != nullptr && u32(at<be<u32>>(g, 0xc)) != 0) {
            const s32 i = group_index(g, hash);
            if (i >= 0) return i;
        }
    }
    for (u32 k = 0; k < u16(at<be<u16>>(record, 0x12)); ++k) {
        const s32 i = group_index(record + u32(at<be<u32>>(record, 0x18 + 4 * k)), hash);
        if (i >= 0) return i;
    }
    return -1;
}

// @gow2 00017ef8  a behaviour name's kind: "IO_" 2, "BRK_" 1, "CSM_" 3 (by prefix), else 0
u32 behaviour_kind2(const char* name) {
    if (name) {
        if (sdk::strnicmp(name, "IO_", 3) == 0) return 2;
        if (sdk::strnicmp(name, "BRK_", 4) == 0) return 1;
        if (sdk::strnicmp(name, "CSM_", 4) == 0) return 3;
    }
    return 0;
}

// @gow2 0001d5c0  (GOW1 script_listener_id) the entity id a listener waits for: its code at +0x98 run once
// (-1: none), the value kept at +0x9c; below 0: the script variables' current one (+0x4c3c)
s32 script_listener_id2(u8* o) {
    const s32 id = s32(param(o, 0x98, 1));
    return id < 0 ? s32(at<be<s32>>(g_005751c0, 4)) : id;
}

// @gow2 000294b4  (GOW1 handler_place) a handler's place: its joint's world matrix times its own (+4), the axes
// made unit length
engine::Mat4* handler_place2(engine::Mat4* out, u8* o) {
    const engine::Mat4 own = at<engine::Mat4>(o, 4);
    auto* m = ptr<engine::Model>(u32(at<be<u32>>(ptr<u8>(u32(at<be<u32>>(o, 0x5c))), 0xfc)));
    const u16 joint = at<be<u16>>(o, 0x44);
    engine::Mat4 jw;
    if (u64(m->stamp) != u64(engine::g_xform_stamp))
        engine::model_joint_world(&jw, m, joint);
    else
        jw = m->world_joints.get()[joint];
    engine::Mat4 r;
    render::mat4_mul(&r, &own, &jw);
    for (int row = 0; row < 3; ++row) {
        const f32 x = r.m[row * 4], y = r.m[row * 4 + 1], z = r.m[row * 4 + 2];
        const f32 k = 1.0f / std::sqrt(z * z + x * x + y * y);
        for (int c = 0; c < 4; ++c) out->m[row * 4 + c] = k * f32(r.m[row * 4 + c]);
    }
    for (int c = 12; c < 16; ++c) out->m[c] = r.m[c];
    return out;
}

// @gow2 00023528 @gow2 000236b4  (GOW1 saved_level_obj_construct) a level object record (not linked); r8 / r9 are passed but
// not read
void saved_level_obj_construct2(u8* s, u16 handler_id, const engine::Mat4* place, const char* name, s16 clip,
                                u32 anim_flags, f32 anim_time, f32 anim_rate, u8 script_anim, u16 listener,
                                u32 hash, u8 kind, s16 state) {
    at<be<u32>>(s, 4) = 0u;
    at<be<u32>>(s, 8) = 0u;
    at<be<u32>>(s, 0) = addr_of(k_saved_level_obj_vt2);   // (after the base 0x5112f0)
    at<be<u32>>(s, 0xc) = engine::name_hash(name, 0);
    at<be<f32>>(s, 0x2c) = anim_time;
    at<be<u16>>(s, 0x14) = handler_id;
    at<be<u16>>(s, 0x16) = listener;
    at<be<s16>>(s, 0x2a) = clip;
    at<be<f32>>(s, 0x30) = anim_rate;
    at<be<u32>>(s, 0x34) = anim_flags;
    at<u8>(s, 0x3a) = script_anim;
    at<be<u32>>(s, 0x10) = hash;
    at<u8>(s, 0x3c) = kind;
    at<be<s16>>(s, 0x38) = state;
    at<u8>(s, 0x3b) = sdk::stricmp(name, "goSavePoint") == 0;
    place_pack(place, &at<be<f32>>(s, 0x18), &at<be<f32>>(s, 0x1c), &at<be<f32>>(s, 0x20), &at<be<u16>>(s, 0x28),
               &at<s8>(s, 0x24), &at<s8>(s, 0x25), &at<s8>(s, 0x26), &at<s8>(s, 0x27));
}

// @gow2 0002bab8  (GOW1 act_level_obj) a level object made (at most the count parameter +0xd8 times, 0: no limit):
// the definition named by +0xa0 ("go" + name) at the handler's place scaled by +0xc0 (its translation kept), its
// clip +0xa8 looked up in that object's animation record (in the handler's level), the animation time +0xb8 and
// rate +0xb0, the behaviour name +0xc8 (its kind and hash), the script-started flag +0xf0 and the state +0xd0;
// the handler's listener id is its entity id. The record is respawned at once and dropped.
void act_level_obj2(LevelScriptObj* lo, engine::Instance*, ScriptEntity*) {
    u8* o = reinterpret_cast<u8*>(lo);
    auto& count = at<be<s32>>(o, 0xf8);
    const s32 max = s32(param(o, 0xd8, 1));
    if (max != 0 && s32(count) >= max) return;
    count = s32(count) + 1;
    const f32 scale = std::bit_cast<f32>(param(o, 0xc0, 0));

    engine::Mat4 where;
    handler_place2(&where, o);
    engine::Mat4 place;
    for (int i = 0; i < 16; ++i) place.m[i] = 0.0f;
    place.m[0] = scale;
    place.m[5] = scale;
    place.m[10] = scale;
    place.m[15] = 1.0f;
    engine::Mat4 scaled;
    render::mat4_mul(&scaled, &place, &where);
    for (int i = 0; i < 12; ++i) place.m[i] = scaled.m[i];
    for (int i = 12; i < 16; ++i) place.m[i] = where.m[i];

    u8* level = ptr<u8>(u32(at<be<u32>>(g_0058cabc, 0x7c * s32(at<be<s16>>(o, 0x4e)) + 0x78)));
    const char* name = go_name2(str(param(o, 0xa0, 3)));
    engine::ObjClass* lc = engine::obj_class_by_index(at<be<u16>>(level, 6));
    lc->vt->slot_40(lc, reinterpret_cast<engine::ObjHdr*>(level + 4));
    u8* clips = find_named_anim_record2(name);
    engine::ObjClass* world = engine::obj_class_by_index(0x16);
    world->vt->slot_44(world);
    const s32 clip = anim_record_index_of2(clips, str(param(o, 0xa8, 3)), level);
    const f32 time = std::bit_cast<f32>(param(o, 0xb8, 0));
    const f32 rate = std::bit_cast<f32>(param(o, 0xb0, 0));
    const u32 kind = behaviour_kind2(str(param(o, 0xc8, 3)));
    const u32 hash = engine::name_hash_or0(str(param(o, 0xc8, 3)));
    const u16 handler = at<be<u16>>(o, 0x46);
    const u32 script_anim = param(o, 0xf0, 2);
    const u16 listener = u16(script_listener_id2(o));
    const u32 state = param(o, 0xd0, 1);
    alignas(8) u8 rec[0x40];
    saved_level_obj_construct2(rec, handler, &place, name, s16(clip), 0xffffffffu, time, rate, u8(script_anim),
                               listener, hash, u8(kind), s16(state));
    saved_level_obj_respawn2(reinterpret_cast<SavedObj*>(rec), o, nullptr, nullptr);
    at<be<u32>>(rec, 0) = addr_of(k_saved_level_obj_vt2);   // (the inlined destructor; then the base 0x5112f0)
}

// @gow2 003a7104  (GOW1 saved_level_obj_destroy) back to the base table (0x5112f0), into its pool (entity pool 12,
// through 0x18834)
void saved_level_obj_destroy2(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    entity_pool12_free2(o);   // 0x18834
}

// @gow2 00019f04  (GOW1 record_handler) a level's handler by its index: the level's visited record's handler
// table (+0x74); null when the level has no record
void* record_handler2(u16 id, void* level) {
    u8* r = visited_record_of2(addr_of(level));
    if (r == nullptr) return nullptr;
    return ptr<void>(u32(ptr<be<u32>>(u32(at<be<u32>>(r, 0x74)))[id]));
}

// @gow2 00019f5c  (GOW1 saved_level_obj_level_find) the record's handler (+0x14) in `level`
void* saved_level_obj_level_find2(SavedObj* o, void* level) {
    return record_handler2(at<be<u16>>(o, 0x14), level);
}

namespace {
// the object a child link of an instance (its class's list slot from g_007eec74) points into; null if none
u8* child_obj2(u8* in, u32 cls) {
    const u32 link = at<be<u32>>(in, 0xb8 + u32(g_007eec74[cls]) * 4);
    return link != 0 && link != 0x14 ? ptr<u8>(link - 0x14) : nullptr;
}
constexpr f32 k_rate_kept = 4242.0f;   // 0x539500: the record's rate meaning "leave the player's own"
template <class R, class... A> R vslot(u8* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(at<be<u32>>(o, 0)));
    return reinterpret_cast<R (*)(u8*, A...)>(vt[slot])(o, a...);
}
}  // namespace

// @gow2 000272dc  (GOW1 saved_level_obj_respawn 0x22290) the record's instance made again by the handler `level`:
// its definition (by the name hash +0xc) looked up in the handler's instance level, placed, with the behaviour its
// kind (+0x3c) names: 2 "PushPull" {hash +0x10, state +0x38}, 1 "Breakable" {hash}, 3 "IO_CSM" {hash, state}, and
// "SavePoint" {state} for a save point (+0x3b). Asked for the id: none for the spawn (the record's listener id
// +0x16 is handed back); else that id, a frozen entity when it is 0. Asked for the joint: the class 15 child's
// root joint, else the model's (+0x8a). Its clip (+0x2a) is played (blend -1; the scripts hear when the longest
// one ends when they started it, +0x3a); with flags (+0x34) or a rate (+0x30) of its own the player is put back to
// the record's time, rate and flags and evaluated; then activated. An instance with no behaviour gets _f8 -1 and
// its class 15 part fully shown. Null when the definition is not loaded.
engine::Instance* saved_level_obj_respawn2(SavedObj* so, void* level, be<u16>* joint, be<u16>* id) {
    u8* o = reinterpret_cast<u8*>(so);
    // the behaviours' data words, as the PS3 lays them out on its stack (sp+0x80)
    struct {
        be<u32> breakable;                        // 0x80
        be<s32> save_point;                       // 0x84
        be<u32> push_pull; be<s32> push_state;    // 0x88
        be<u32> io_csm; be<s32> io_state;         // 0x90
    } words;
    SpawnBehaviour behaviours[4];
    s32 count = 0;
    const s8 kind = s8(at<u8>(o, 0x3c));
    const s32 state = s32(s16(at<be<s16>>(o, 0x38)));
    if (kind == 2) {
        words.push_pull = u32(at<be<u32>>(o, 0x10));
        words.push_state = state;
        behaviours[count].name = "PushPull";
        behaviours[count].data = &words.push_pull;
        ++count;
    }
    if (kind == 1) {
        words.breakable = u32(at<be<u32>>(o, 0x10));
        behaviours[count].name = "Breakable";
        behaviours[count].data = &words.breakable;
        ++count;
    }
    if (kind == 3) {
        words.io_csm = u32(at<be<u32>>(o, 0x10));
        words.io_state = state;
        behaviours[count].name = "IO_CSM";
        behaviours[count].data = &words.io_csm;
        ++count;
    }
    if (at<u8>(o, 0x3b) != 0) {
        words.save_point = state;
        behaviours[count].name = "SavePoint";
        behaviours[count].data = &words.save_point;
        ++count;
    }

    // the handler's instance level's owner entered around the lookup, then the world level (class 22)
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* il = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(at<be<u32>>(level, 0x5c)))));
    u8* owner = ptr<u8>(u32(at<be<u32>>(il, 0x88)));
    engine::ObjClass* oc = engine::obj_class_by_index(at<be<u16>>(owner, 6));
    oc->vt->slot_40(oc, reinterpret_cast<engine::ObjHdr*>(owner + 4));
    const void* def = engine::find_hashed(at<be<u32>>(o, 0xc));
    engine::ObjClass* world = engine::obj_class_by_index(0x16);
    world->vt->slot_44(world);
    if (def == nullptr) return nullptr;

    u32 eid = 0;
    s32 frozen = 0;
    if (id == nullptr) {
        eid = at<be<u16>>(o, 0x16);
        frozen = eid == 0;
    }
    engine::Mat4 xform;
    place_unpack(at<be<f32>>(o, 0x18), at<be<f32>>(o, 0x1c), at<be<f32>>(o, 0x20), &xform, at<be<u16>>(o, 0x28),
                 at<s8>(o, 0x24), at<s8>(o, 0x25), at<s8>(o, 0x26), at<s8>(o, 0x27));
    engine::Instance* in = script_spawn2(level, &xform, at<be<u32>>(o, 0xc), eid, frozen, count, behaviours, 0, 0);
    if (in == nullptr) return nullptr;
    u8* raw = reinterpret_cast<u8*>(in);
    if (joint != nullptr) {
        if (u8* part = child_obj2(raw, 15)) {
            const u32 draw = at<be<u32>>(part, 0xe8);
            *joint = *ptr<be<u16>>(u32(*ptr<be<u32>>(draw)) + 0x14);
        } else {
            *joint = *ptr<be<u16>>(u32(at<be<u32>>(raw, 0xfc)) + 0x8a);
        }
    }
    if (id != nullptr) *id = at<be<u16>>(o, 0x16);

    const s16 clip = at<be<s16>>(o, 0x2a);
    const u32 flags = at<be<u32>>(o, 0x34);
    const f32 rate = at<be<f32>>(o, 0x30);
    if (clip >= 0) {
        if (u8* anim = child_obj2(raw, engine::kClassAnim)) {
            auto* a = reinterpret_cast<engine::Obj*>(anim);
            be<u32> started[0x80];
            const u32 n = engine::anim_play_clip2(-1.0f, a, u32(s32(clip)), started, 0x80, 1, 0);
            if (n != 0) {
                u8* longest = nullptr;
                f32 most = 0.0f;
                for (u32 i = 0; i < n; ++i) {
                    u8* e = ptr<u8>(u32(started[i]));
                    if (e == nullptr) continue;
                    if (flags != 0xffffffffu || rate != k_rate_kept) vslot<void>(e, 7);
                    if (at<u8>(o, 0x3a) == 0) continue;
                    f32 len = 0.0f;
                    if (const u32 c = at<be<u32>>(e, 0x3c)) len = *ptr<be<f32>>(c + 0x14);
                    if (len > most) {
                        most = len;
                        longest = e;
                    }
                }
                // the scripts hear when that clip is done (the PS3 adds 0x4d1c to the script variables' base
                // 0x570588: the listener 0x5752a4, SCR_Entities +0x58, table 0x5112d0. The port's globals are
                // separate arrays, so that sum pointed past them at a word that was not a vtable: b183)
                if (longest != nullptr) at<be<u32>>(longest, 0x44) = addr_of(g_0057524c) + 0x58;
            }
            if (flags != 0xffffffffu || rate != k_rate_kept) {
                auto& own_rate = at<be<f32>>(anim, 0x2c);
                const f32 step = f32(own_rate) * engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(anim),
                                                                       s16(at<be<s16>>(anim, 0x2a)));
                engine::anim_player_seek2(anim, f32(at<be<f32>>(o, 0x2c)) - step);
                own_rate = rate;
                if (flags != 0xffffffffu) {
                    engine::anim_player_clear_eval_flags(a, 7);
                    engine::anim_player_set_eval_flags(a, flags | 0x8000000u);
                } else {
                    engine::anim_player_set_eval_flags(a, 0x8000000u);
                }
                engine::anim_player_update2(a);
            }
            if (!(u16(at<be<u16>>(anim, 4)) & 4)) {
                engine::ObjClass* ac = engine::obj_class_by_index(at<be<u16>>(anim, 2));
                ac->vt->activate(ac, reinterpret_cast<engine::ObjHdr*>(anim));
            }
        }
    }

    if (count == 0) {
        at<be<s32>>(raw, 0xf8) = -1;
        if (u8* part = child_obj2(raw, 15)) c13_part_set_alpha2(reinterpret_cast<engine::C13Part*>(part), 1.0f);
    }
    return in;
}


// ---- the enemy spawn record (0x40 bytes, table 0x512260; GOW1 SavedSpawn, table 0x4d2c70). GOW2's: +0xc handler,
// +0xe entity id, +0x10 the place packed (pos +0x10..+0x18, quat bytes +0x1c..+0x1f, scale +0x20), +0x24 its 0x1c
// bytes of spawn data: +0x24 the enemy template's name hash, +0x28 the site number (s16), +0x2a, +0x2c a name hash,
// +0x30 / +0x32 (patrol number), +0x34.., the behaviour reads them from +0x24

void saved_spawn_destroy2(SavedObj* o);
u32 saved_spawn_data_size2(SavedObj* o);
void* saved_spawn_level_find2(SavedObj* o, void* level);
engine::Instance* saved_spawn_respawn2(SavedObj* so, void* spawner, be<u16>* joint, be<u16>* id);
u32 saved_spawn_kind(SavedObj*);   // 0x3a6fcc (gow1/game/script_spawn.cpp)

namespace {
#define R(f) reinterpret_cast<VFn>(f)
const VFn k_saved_spawn_vt2[] = {
    R(saved_spawn_dtor), R(saved_spawn_destroy2), R(saved_spawn_kind), R(saved_spawn_data_offset),
    R(saved_spawn_data_size2), R(saved_spawn_level_find2), R(saved_spawn_respawn2), R(saved_obj_save2),
    R(saved_obj_load2), nullptr, nullptr, nullptr};   // 0x512260
#undef R
}  // namespace

// @gow2 003a70c8  (GOW1 saved_spawn_destroy) back to the base table, into entity pool 13 (through 0x18864)
void saved_spawn_destroy2(SavedObj* o) {
    o->vt = &g_saved_obj_vt;
    entity_pool13_free2(o);   // 0x18864
}

// @gow2 003a6fd4  the data's size: from its offset (slot 3) to the record's end (0x40)
u32 saved_spawn_data_size2(SavedObj* o) { return 0x40 - o->vt->data_offset(o); }

// @gow2 00019f64  (GOW1 saved_spawn_level_find 0x1abfc) the record's handler (+0xc) in `level`; none there and
// `level` is the loaded zone level of the slot record 0x576644 (+0x1c bit 4, +0x14): the object whose code runs
void* saved_spawn_level_find2(SavedObj* o, void* level) {
    if (void* h = record_handler2(at<be<u16>>(o, 0xc), level)) return h;
    u8* slot = ptr<u8>(u32(g_00576644));
    const u32 zone = (u32(at<be<u32>>(slot, 0x1c)) & 4) ? u32(at<be<u32>>(slot, 0x14)) : 0u;
    if (zone != addr_of(level)) return nullptr;
    return ptr<void>(u32(g_00572178));
}

// @gow2 00023840 @gow2 0002394c  (GOW1 saved_spawn_construct 0x24a70) a spawn record (not linked) for the handler, the place packed,
// the entity id and the 0x1c bytes of spawn data
void saved_spawn_construct2(u8* s, u16 handler_id, const engine::Mat4* place, const be<u32>* data, u16 entity_id) {
    at<be<u32>>(s, 4) = 0u;
    at<be<u32>>(s, 8) = 0u;
    at<be<u32>>(s, 0) = addr_of(&g_saved_obj_vt);
    at<be<u16>>(s, 0xc) = handler_id;
    at<be<u16>>(s, 0xe) = entity_id;
    at<be<u32>>(s, 0) = addr_of(k_saved_spawn_vt2);
    place_pack(place, &at<be<f32>>(s, 0x10), &at<be<f32>>(s, 0x14), &at<be<f32>>(s, 0x18), &at<be<u16>>(s, 0x20),
               &at<s8>(s, 0x1c), &at<s8>(s, 0x1d), &at<s8>(s, 0x1e), &at<s8>(s, 0x1f));
    for (u32 i = 0; i < 7; ++i) at<be<u32>>(s, 0x24 + 4 * i) = u32(data[i]);
}

namespace {
// the slot record 0x576644's zone level (+0x14 while +0x1c has bit 4), else null
u8* zone_level2() {
    u8* slot = ptr<u8>(u32(g_00576644));
    return (u32(at<be<u32>>(slot, 0x1c)) & 4) ? ptr<u8>(u32(at<be<u32>>(slot, 0x14))) : nullptr;
}
void level_enter2(u8* level) {
    if (level == nullptr) return;   // (the PS3 enters through a null level here; never seen)
    engine::ObjClass* c = engine::obj_class_by_index(at<be<u16>>(level, 6));
    c->vt->slot_40(c, reinterpret_cast<engine::ObjHdr*>(level + 4));
}
u8* spawner_level_owner2(void* spawner) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* il = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(at<be<u32>>(spawner, 0x5c)))));
    return ptr<u8>(u32(at<be<u32>>(il, 0x88)));
}
void world_leave2() {
    engine::ObjClass* world = engine::obj_class_by_index(0x16);
    world->vt->slot_44(world);
}
const u8* rel2(const u8* p) {
    const u32 off = *reinterpret_cast<const be<u32>*>(p);
    return off ? p + s32(off) : nullptr;   // (offsets may be negative)
}
}  // namespace

// @gow2 00027938  (GOW1 saved_spawn_respawn 0x22848) the record's enemy spawned by its handler: the enemy template
// (by the hash +0x24, in the spawner's level, else the zone level) names its model (template +0 -> +0: "go..." name)
// and by its kind byte (template +4 ->) the behaviour: 1..4 and 9.. "Enemy1", 5 "PegasusEnemy", 6 "Pegasus", 7 / 8
// "Reactive" (0: none spawned), given the record's data (+0x24); its site waypoint ("CLI_WYP_Site<n>") forgotten
// (-1) when the level has none. Asked for the joint / id: the entity's root joint and the record's id (the spawn
// gets none); else it gets the record's id (a frozen entity when that is 0). Null when the model is not loaded.
engine::Instance* saved_spawn_respawn2(SavedObj* so, void* spawner, be<u16>* joint, be<u16>* id) {
    u8* s = reinterpret_cast<u8*>(so);
    char site[0x40];
    std::snprintf(site, sizeof site, "CLI_WYP_Site%d", s32(at<be<s16>>(s, 0x28)));
    const u32 hash_t = at<be<u32>>(s, 0x24);
    u8* owner = spawner_level_owner2(spawner);
    auto* t = static_cast<const u8*>(engine::find_named_hash2(hash_t, owner));
    bool from_zone = false;
    if (t != nullptr) {
        level_enter2(owner);
    } else {
        t = static_cast<const u8*>(engine::find_named_hash2(hash_t, zone_level2()));
        from_zone = true;
        level_enter2(zone_level2());
    }
    // (the PS3 reads the name through a missing template as well)
    const char* model = t ? reinterpret_cast<const char*>(rel2(rel2(t))) : nullptr;
    const u32 hash = engine::name_hash(model, 0);
    const void* def = engine::find_hashed(hash);
    if (from_zone) {
        world_leave2();
        level_enter2(spawner_level_owner2(spawner));
    }
    void* wyp = engine::find_named(site);
    world_leave2();
    if (std::getenv("GOWC_SPAWNLOG"))   // (PC test aid)
        std::fprintf(stderr, "spawn: model %s def %d kind %d\n", model ? model : "-", def ? 1 : 0, t ? s32(*rel2(t + 4)) : -1);
    if (def == nullptr) return nullptr;
    const u8 kind = *rel2(t + 4);
    const char* behaviour = "Enemy1";
    switch (kind) {
    case 0: return nullptr;
    case 5: behaviour = "PegasusEnemy"; break;
    case 6: behaviour = "Pegasus"; break;
    case 7:
    case 8: behaviour = "Reactive"; break;
    default: break;
    }
    if (wyp == nullptr) at<be<s16>>(s, 0x28) = -1;
    SpawnBehaviour beh[1];
    beh[0].name = behaviour;
    beh[0].data = s + 0x24;
    u32 eid = 0;
    s32 frozen = 0;
    if (id == nullptr) {
        eid = at<be<u16>>(s, 0xe);
        frozen = eid == 0;
    }
    engine::Mat4 xform;
    place_unpack(at<be<f32>>(s, 0x10), at<be<f32>>(s, 0x14), at<be<f32>>(s, 0x18), &xform, at<be<u16>>(s, 0x20),
                 at<s8>(s, 0x1c), at<s8>(s, 0x1d), at<s8>(s, 0x1e), at<s8>(s, 0x1f));
    if (std::getenv("GOWC_SPAWNLOG")) {   // (n1 test aid: the place it is made at)
        f32 m[16];
        for (int i = 0; i < 16; ++i) m[i] = f32(xform.m[i]);
        std::fprintf(stderr, "spawn: respawn at %.1f %.1f %.1f rows %.2f %.2f %.2f / %.2f %.2f %.2f / %.2f %.2f %.2f site %d id %u\n", m[12], m[13], m[14],
                     m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10], s32(at<be<s16>>(s, 0x28)), u32(at<be<u16>>(s, 0xe)));
    }
    // (fix: the last argument is the from-zone flag, r24 stored at 0x27c34; it was 0, so a template
    // found only in the zone level (pega10's CRT_Pegasus in R_Pegasus) was looked up in the spawner's level and no
    // Pegasus was made)
    engine::Instance* in = script_spawn2(spawner, &xform, hash, eid, frozen, 1, beh, 0, from_zone ? 1 : 0);
    if (in == nullptr) return nullptr;
    if (joint != nullptr) {
        u8* raw = reinterpret_cast<u8*>(in);
        if (u8* part = child_obj2(raw, 15)) {
            *joint = *ptr<be<u16>>(u32(*ptr<be<u32>>(u32(at<be<u32>>(part, 0xe8)))) + 0x14);
        } else {
            *joint = *ptr<be<u16>>(u32(at<be<u32>>(raw, 0xfc)) + 0x8a);
        }
    }
    if (id != nullptr) *id = at<be<u16>>(s, 0xe);
    return in;
}

// @gow2 0002ca34  (GOW1 act_spawn_enemy 0x27a0c) an enemy spawned at the handler's place: the enemy template named
// by +0xc0 (looked up in the handler's level, else the zone level; none: nothing), the site +0xc8, +0xd0, a name
// +0xd8 (hashed), +0xe0 and the patrol number from a "patrol<n>" string +0xe8 (else -1) into a spawn record on the
// stack, spawned at once for the handler's listener id and dropped
void act_spawn_enemy2(LevelScriptObj* lo, engine::Instance*, ScriptEntity*) {
    u8* o = reinterpret_cast<u8*>(lo);
    const char* tname = str(param(o, 0xc0, 3));
    level_enter2(spawner_level_owner2(o));
    alignas(4) u8 data[0x1c] = {};
    at<be<u32>>(data, 0) = tname ? engine::name_hash_or0(tname) : 0u;   // 0x17cc0
    void* t = tname ? engine::find_named2(tname, nullptr) : nullptr;   // 0x19ec0
    world_leave2();
    if (std::getenv("GOWC_SPAWNLOG"))   // (PC test aid)
        std::fprintf(stderr, "spawn: %s template %s found %d zone %d\n", lo->name.get(), tname ? tname : "-", t ? 1 : 0,
                     zone_level2() && tname && engine::find_named2(tname, zone_level2()) ? 1 : 0);
    if (t == nullptr) {
        u8* zone = zone_level2();
        if (zone == nullptr) return;
        if (tname == nullptr || engine::find_named2(tname, zone) == nullptr) return;
    }
    at<be<u32>>(data, 8) = engine::name_hash_or0(str(param(o, 0xd8, 3)));
    at<be<u16>>(data, 4) = u16(param(o, 0xc8, 1));
    at<be<u16>>(data, 6) = u16(param(o, 0xd0, 1));
    at<be<u16>>(data, 0xc) = u16(param(o, 0xe0, 1));
    at<be<u16>>(data, 0xe) = 0xffff;
    if (const char* patrol = str(param(o, 0xe8, 3))) {
        if (sdk::strnicmp(patrol, "patrol", 6) == 0) at<be<u16>>(data, 0xe) = u16(std::strtoul(patrol + 6, nullptr, 10));
    }
    at<u8>(data, 0x18) = 1;
    at<u8>(data, 0x16) = 0;
    at<be<u32>>(data, 0x10) = 0u;
    at<u8>(data, 0x17) = 0xff;
    at<be<u16>>(data, 0x14) = 0xffff;
    const u16 handler = at<be<u16>>(o, 0x46);
    engine::Mat4 place;
    handler_place2(&place, o);
    const u16 listener = u16(script_listener_id2(o));
    alignas(8) u8 rec[0x40];
    saved_spawn_construct2(rec, handler, &place, reinterpret_cast<const be<u32>*>(data), listener);
    saved_spawn_respawn2(reinterpret_cast<SavedObj*>(rec), o, nullptr, nullptr);
    at<be<u32>>(rec, 0) = addr_of(&g_saved_obj_vt);   // (the inlined destructor)
}

// @gow2 0002d9f0  a spawner handler that may spawn now: its count +0xa0 (an int parameter) above the spawned +0xf0,
// and its template +0xc0 (a name parameter) found, with free cached instances of the template's model (the
// template's self-relative record, then its self-relative name)
s32 spawner_ready2(u8* o) {
    if (s32(param(o, 0xa0, 1)) <= s32(u32(at<be<u32>>(o, 0xf0)))) return 0;
    u8* t = static_cast<u8*>(engine::find_named2(str(param(o, 0xc0, 3)), nullptr));
    if (t == nullptr) return 0;
    const u32 a = at<be<u32>>(t, 0);
    u8* r = a ? ptr<u8>(addr_of(t) + a) : nullptr;
    const u32 b = r ? u32(at<be<u32>>(r, 0)) : 0u;
    const char* name = b ? ptr<const char>(addr_of(r) + b) : nullptr;
    return engine::instance_cache_free_named2(name);
}

// @gow2 0001df44  GOW1 spawn_handler_count_reached 0x1e25c (GOW2's parameters 8 lower, the count at +0xf4): the
// handler's count (parameter 1, +0xa8; -1: none) reached
s32 spawn_handler_count_reached2(u8* h) {
    const s32 want = s32(param(h, 0xa8, engine::kScriptInt));
    if (want == -1) return 0;
    return want <= s32(at<be<s32>>(h, 0xf4)) ? 1 : 0;
}

// @gow2 00017cc0  a name's hash (0 for a null name)
u32 name_hash_of2(u32 name) { return name ? engine::name_hash_or0(ptr<const char>(name)) : 0u; }

// @gow2 00019ec0  the object named `name` in `level` (null for a null name)
void* find_named_or0_2(u32 name, u8* level) {
    return name ? engine::find_named2(ptr<const char>(name), level) : nullptr;
}

// @gow2 0001d55c  (GOW1 handler_on_run 0x1d1b8) the handler's "on run" code (+0x88, kind 4) run once
void handler_on_run2(u8* h) { param(h, 0x88, 4); }

// @gow2 0001b910  (GOW1 spawn_handler_find 0x1ab00) the level's spawn handler named `name` (stricmp; the names at
// +0x58 of the record's handlers, +0x72 count, +0x74 list); a level without a record: the two permanent records'
// (g_0058cabc, 0x7c each). Checked against the asm.
u8* spawn_handler_find2(const char* name, u32 level) {
    auto search = [&](u8* r) -> u8* {
        const u32 n = at<be<u16>>(r, 0x72);
        const be<u32>* hs = ptr<be<u32>>(u32(at<be<u32>>(r, 0x74)));
        for (u32 i = 0; i < n; ++i) {
            u8* h = ptr<u8>(u32(hs[i]));
            if (h && sdk::stricmp(ptr<const char>(u32(at<be<u32>>(h, 0x58))), name) == 0) return h;
        }
        return nullptr;
    };
    if (u8* r = visited_record_of2(level)) return search(r);
    for (u32 k = 0; k < 2; ++k)
        if (u8* h = search(g_0058cabc + 0x7c * k)) return h;
    return nullptr;
}

namespace {
// the 0x1c bytes of spawn data from the handler's parameters: +0 the enemy template's hash (+0xc0), +4 (+0xc8),
// +6 the site (+0xd0), +8 a name's hash (+0xd8), +0xc (+0xe0), +0xe the patrol number ("patrol<n>", +0xe8; else
// -1), +0x10 0, +0x14 -1, +0x18 1. Only the hash is set when the template is not found (false).
bool spawn_params_fill2(u8* h, u8* out) {
    at<be<u32>>(out, 0) = name_hash_of2(param(h, 0xc0, 3));
    if (!find_named_or0_2(param(h, 0xc0, 3), nullptr)) return false;
    at<be<u32>>(out, 8) = engine::name_hash_or0(str(param(h, 0xd8, 3)));
    at<be<u16>>(out, 4) = u16(param(h, 0xc8, 1));
    at<be<u16>>(out, 6) = u16(param(h, 0xd0, 1));
    const u32 e0 = param(h, 0xe0, 1);
    at<be<u16>>(out, 0xe) = 0xffff;
    at<be<u16>>(out, 0xc) = u16(e0);
    if (const char* pt = str(param(h, 0xe8, 3)); pt && sdk::strnicmp(pt, "patrol", 6) == 0)
        at<be<u16>>(out, 0xe) = u16(std::strtoul(pt + 6, nullptr, 10));
    at<be<u16>>(out, 0x14) = 0xffff;
    out[0x18] = 1;
    at<be<u32>>(out, 0x10) = 0u;
    return true;
}
}  // namespace

// @gow2 0002ce00  (GOW1 spawn_handler_params 0x1dfe8, GOW2's 0x1c bytes) the handler's spawn data (above).
// Checked against the asm.
void spawn_handler_params2(u8* h, u8* out) { spawn_params_fill2(h, out); }

// @gow2 0002d630  (GOW1 spawn_handler_spawn 0x255fc) without data: the limit (+0xa0, 0 = none) checked against the
// spawns made (+0xf0), the count raised, the handler's own data taken (none: nothing spawned). Then the handler's
// "on run" code, and a spawn record for its id (+0x46) and listener respawned (its instance returned). Checked
// against the asm.
engine::Instance* spawn_handler_spawn2(u8* h, u8* data, const engine::Mat4* place) {
    alignas(16) u8 own[0x20];
    if (!data) {
        const s32 limit = s32(param(h, 0xa0, 1));
        const s32 made = at<be<s32>>(h, 0xf0);
        if (limit != 0 && made >= limit) return nullptr;
        at<be<s32>>(h, 0xf0) = made + 1;
        if (!spawn_params_fill2(h, own)) return nullptr;
        data = own;
    }
    handler_on_run2(h);
    const u16 id = at<be<u16>>(h, 0x46);
    alignas(16) u8 rec[0x40];
    saved_spawn_construct2(rec, id, place, reinterpret_cast<const be<u32>*>(data), u16(script_listener_id2(h)));
    engine::Instance* in = saved_spawn_respawn2(reinterpret_cast<SavedObj*>(rec), h, nullptr, nullptr);
    at<be<u32>>(rec, 0) = addr_of(&g_saved_obj_vt);   // (the inlined destructor)
    return in;
}

}  // namespace gowc::game

namespace gowc::game {
u32 saved_spawn_vt_addr2() { return addr_of(k_saved_spawn_vt2); }   // (its table, for records_save2.cpp's record read)
}  // namespace gowc::game

namespace gowc::game {
u32 saved_level_obj_vt_addr2() { return addr_of(k_saved_level_obj_vt2); }   // (its table, for records_save2.cpp's record read)
}  // namespace gowc::game
