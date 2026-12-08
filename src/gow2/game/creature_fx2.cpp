// SuperMedo God of War Collection PC - decompiled GOW2: a creature's ground effects (GOW1 src/gow1/foe/creature_fx.cpp):
// the landing's sound and dust, the ground material's sound, the named sound of what it rides, the ledge landing.
// A creature's ground materials: +0x254 / +0x260 standing (the material record and the level set it lies in),
// +0x258 / +0x264 in the air, +0x25c / +0x268 the ledge; its sound emitter is +0x1a0. A material's "MaterialFX"
// entry (found by the hash at the material's g_0057685c word): +0xc the effect's hash, +0x1c / +0x20 its sounds.
#include <cmath>
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow2/engine/coll2.h"
#include "gow1/engine/object.h"
#include "gow2/game/effect_handle2.h"
#include "gow2/game/follow_cam2.h"

extern "C" {
extern gowc::be<gowc::u32> g_0057685c;   // a material's "MaterialFX" hash offset
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level
}

namespace gowc::engine {
void c26_obj_play2(void* emitter, u32 sound);              // 0x2a3f68 (c26_server2.cpp)
void c26_obj_set_switch2(void* emitter, s32 i, s32 v);     // 0x2a368c (c26_server2.cpp)
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
u32 hashed_sound_find2(u32 hash);                          // 0x2a935c (c26_server2.cpp)
Instance* instance_from_hash2(u32 hash);                   // 0x24edd8 (instance2.cpp)
}

namespace gowc::game {
void blood_emitter_add2(u32 handle, s16 joint, engine::Vec4 dir, engine::Vec4 pos, u8 world_dir);   // 0xd3b50 (blood_spots2.cpp)
}  // namespace gowc::game
namespace gowc::game {
void cam_shake_at2(u32 cam, u8* def);   // 0x56794 (move_events2.cpp)
namespace {
be<u32>& w(const void* base, u32 off) {
    return *reinterpret_cast<be<u32>*>(const_cast<u8*>(static_cast<const u8*>(base)) + off);
}
be<f32>& f(const void* base, u32 off) {
    return *reinterpret_cast<be<f32>*>(const_cast<u8*>(static_cast<const u8*>(base)) + off);
}
u8* p8(u32 a) { return ptr<u8>(a); }
engine::ObjClass* class_of(const void* o) {
    return engine::obj_class_by_index(u16(*reinterpret_cast<const be<u16>*>(static_cast<const u8*>(o) + 2)));
}
// the level set `set` made the current one (its class's slot 0x40) / the world's back (slot 0x44)
void push_set(u32 set) {
    auto* h = ptr<engine::ObjHdr>(set + 4);
    engine::ObjClass* c = class_of(h);
    c->vt->slot_40(c, h);
}
void pop_set() {
    engine::ObjClass* world = engine::obj_class_by_index(0x16);
    world->vt->slot_44(world);
}
// the level an object lives in (class 1's slot 0x50)
u8* level_of(void* o) {
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    return static_cast<u8*>(c1->vt->slot_50(c1, static_cast<engine::ObjHdr*>(o)));
}
void* body(u8* c) { return p8(w(c, 0x1a0)); }
}  // namespace

// @gow2 000b9c48  (GOW1 creature_find_in_set 0xa76b4's lookup) the object with the hash `hash` in the level set `set`
u32 find_in_set2(u32 hash, u32 set) { return engine::level_find_hash(p8(set), hash); }

// @gow2 000b9c00  (GOW1 mfx_camera_shake) a MaterialFX entry's camera shake (+4, self-relative; none: nothing) started
// on the follow camera (0x576c6c)
void mfx_camera_shake2(u8* entry) {
    const u32 off = w(entry, 4);
    const u32 def = u32(off + addr_of(entry + 4));
    if (off && def) cam_shake_at2(u32(g_follow_vols2.state), p8(def));
}

// @gow2 000b9e4c  (GOW1 creature_mfx_sound 0xa75b8) a MaterialFX entry's sound (+0x18, a hash, looked up in `set`)
// played on `emitter`; returns it (0: none)
u32 creature_mfx_sound2(void* entry, u32 set, u32 emitter) {
    const u32 hash = w(entry, 0x18);
    if (!hash) return 0;
    const u32 s = find_in_set2(hash, set);
    if (s) engine::c26_obj_play2(p8(emitter), s);
    return s;
}

// @gow2 000b9ee0  (GOW1 creature_mfx_effect 0xa7e84) a MaterialFX entry's effect (+0x14, a hash, found with `set`
// current; the entry's camera shake too) made at `pos` facing `up` (looped), hung on `parent` / `joint`; *out = its
// object handle (0: none made or it died)
be<u32>* creature_mfx_effect2(be<u32>* out, void* entry, engine::Vec4 pos, engine::Vec4 up, u32 set,
                              engine::Instance* parent, s32 joint) {
    u8* en = static_cast<u8*>(entry);
    if (u32(w(en, 0x14))) {
        push_set(set);
        engine::Instance* fx = engine::instance_from_hash2(w(en, 0x14));
        mfx_camera_shake2(en);
        if (!fx) {
            pop_set();
        } else {
            orb::FxHandle2* h = orb::fx_handle_alloc2(p8(w(level_of(fx), 0x88)));
            orb::fx_handle_construct_up2(h, fx, 1, pos, up, parent, joint);
            pop_set();
            if (h && s32(u32(h->flags)) >= 0 && h->instance) {
                *out = u32(h->handle);
                return out;
            }
        }
    }
    *out = 0u;
    return out;
}

// @gow2 000b9b60  (GOW1 mfx_blood 0xa6cf0) a MaterialFX entry's blood (+0x2b bit 2): an emitter on the handle's joint
// (the direction and point in the joint's frame; `world_dir` for a direction that stays in the world)
void mfx_blood2(u8* entry, u32 handle, s32 joint, engine::Vec4 dir, engine::Vec4 pos, s32 world_dir) {
    if (entry[0x2b] & 2) blood_emitter_add2(handle, s16(joint), dir, pos, u8(world_dir));
}

// @gow2 000ba128  (GOW1 mfx_contact_effect 0xa6f2c) a MaterialFX entry's contact effect (+8, a hash, found with `set`
// current; the entry's camera shake too) made at `pos` facing `up`, hung on `parent` / `joint`, its emitters' rate
// scaled by `rate`
void mfx_contact_effect2(f32 rate, u8* entry, engine::Vec4 pos, engine::Vec4 up, u32 set, engine::Instance* parent,
                         s32 joint) {
    if (!u32(w(entry, 8))) return;
    push_set(set);
    mfx_camera_shake2(entry);
    if (engine::Instance* fx = engine::instance_from_hash2(w(entry, 8))) {
        orb::FxHandle2* h = orb::fx_handle_alloc2(p8(w(level_of(fx), 0x88)));
        orb::fx_handle_construct_up2(h, fx, 0, pos, up, parent, joint);
        if (h) orb::fx_handle_set_rate2(h, rate);
    }
    pop_set();
}

// @gow2 000ba32c  (GOW1 creature_land_fx 0xa781c) a landing's MaterialFX entry played at `pos`: its sound (+0x1c,
// looked up in `set`) on the creature's emitter with switch 0 = 3, and its effect (+0xc, a hash, found with `set`
// current) at pos facing `up`, free
void creature_land_fx2(u8* entry, u8* c, u32 set, engine::Vec4 pos, engine::Vec4 up) {
    if (const u32 s = find_in_set2(w(entry, 0x1c), set)) {
        void* b = body(c);
        engine::c26_obj_set_switch2(b, 0, 3);
        engine::c26_obj_play2(b, s);
    }
    if (!u32(w(entry, 0xc))) return;
    push_set(set);
    if (engine::Instance* fx = engine::instance_from_hash2(w(entry, 0xc))) {
        orb::FxHandle2* h = orb::fx_handle_alloc2(p8(w(level_of(fx), 0x88)));
        orb::fx_handle_construct_up2(h, fx, 0, pos, up, nullptr, 0);
    }
    pop_set();
}

// @gow2 000b9c7c  (GOW1 creature_material_sound 0xa7758) the sound of the ground's material on the creature's emitter,
// with switch 0 set to `kind`: in the air (state 0x20) the air material (+0x258 / +0x264), else with state 0x800 the
// standing one (+0x254 / +0x260); `second` picks the entry's second sound (+0x20, else +0x1c)
void creature_material_sound2(u8* c, s32 kind, s32 second) {
    const u32 st = w(c, 0x168);
    u32 mat, set;
    if (st & 0x20) {
        mat = w(c, 0x258);
        set = w(c, 0x264);
    } else if (st & 0x800) {
        mat = w(c, 0x254);
        set = w(c, 0x260);
    } else {
        return;
    }
    if (!mat || !set) return;
    auto* entry = static_cast<u8*>(engine::find_named_hash2(w(p8(mat + u32(g_0057685c)), 0), nullptr));
    if (!entry) return;
    const u32 s = find_in_set2(w(entry, second ? 0x20 : 0x1c), set);
    if (!s) return;
    void* b = body(c);
    engine::c26_obj_set_switch2(b, 0, kind);
    engine::c26_obj_play2(b, s);
}

// @gow2 000b9d80  (GOW1 creature_named_sound 0xa6e78) with state bit 0x400, the sound named by the self-relative
// string at +0x34 of the creature's slot-7 object's +0x2b8 (found in the current frame or the world) on its emitter
void creature_named_sound2(u8* c) {
    if (!(u32(w(c, 0x168)) & 0x400)) return;
    u8* d = engine::vcall<u8*>(c, 7);
    const u32 at_ = u32(w(d, 0x2b8)) + 0x34;
    const u32 r = w(p8(at_), 0);
    const char* name = reinterpret_cast<const char*>(p8(r ? r + at_ : 0u));
    if (name[0] == 0) return;
    if (void* s = engine::find_named(name)) engine::c26_obj_play2(body(c), addr_of(s));
}

s32 model_find_joint2(engine::Model* m, u32 hash);   // 0x256c6c (creature2.cpp)

// @gow2 000ba570  (GOW1 creature_joint_fx 0xa7a28) a footstep at joint j. Not in the air (+0x36c bit 22 clear) the
// standing material's (+0x254, set +0x260) MaterialFX entry gives only the sound. Otherwise a segment 6 up / 6 down
// through the joint finds the ground: its material's entry and its group (shape +0x48) as the set; the entry's effect
// (+0x10, a hash) is put at the joint (attached to it with entry byte +0x2b bit 3, facing the instance's row 2 with bit
// 2, else up). The sound (+0x1c, found in the set) plays on the emitter (+0x1a0) with switch 0 = kind; kind -1: 0 / 1 /
// 2 by the speed (+0xe0..) against 16 * the run speed +0x15c (below 1/3, below 2/3, else)
void creature_joint_fx2(u8* c, s32 j, s32 kind) {
    u8* entry = nullptr;
    u32 set = 0;
    if (!(u32(w(c, 0x36c)) & 0x00400000u)) {
        set = w(c, 0x260);
        if (!set) return;
        entry = static_cast<u8*>(engine::find_named_hash2(w(p8(u32(w(c, 0x254)) + u32(g_0057685c)), 0), nullptr));
        if (!entry) return;
    } else {
        u8* in = p8(w(c, 4));
        auto* model = ptr<engine::Model>(u32(w(in, 0xfc)));
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        u8* jm = p8(u32(w(model, 0x54)) + u32(j) * 0x40);
        const f32 x = f(jm, 0x30), y = f(jm, 0x34), z = f(jm, 0x38), wv = f(jm, 0x3c);
        CollQuery2& q = coll_query2();
        q._20 = 0u;
        q._00 = 0x80000000u;
        q.flags = 2u;
        q.mask = 0u;
        q.report = nullptr;
        q._10[0] = 0u;
        q._10[1] = addr_of(in);
        q._10[2] = 0u;
        q.data = 0u;
        const engine::Vec4 pos{x, y, z, wv};
        if (level_hit_segment2(u32(g_006b9ce8), engine::Vec4{x + 0.0f, y + 6.0f, z + 0.0f, wv + 0.0f},
                               engine::Vec4{x, y - 6.0f, z, wv}) == 0)
            return;
        const CollHit2& h = coll_hit2();
        if (const u32 shape = h.shape) set = w(p8(shape), 0x48);
        entry = static_cast<u8*>(engine::find_named_hash2(w(p8(u32(h.material) + u32(g_0057685c)), 0), nullptr));
        if (!entry) return;
        if (u32(w(entry, 0x10))) {
            push_set(set);
            if (engine::Instance* fx = engine::instance_from_hash2(w(entry, 0x10))) {
                const u8 fl = entry[0x2b];
                engine::Instance* parent = ptr<engine::Instance>(addr_of(in));
                s32 joint = j;
                if (!(fl & 8)) {
                    parent = nullptr;
                    joint = -1;
                }
                engine::Vec4 up{0.0f, 1.0f, 0.0f, 0.0f};
                if (fl & 4) up = engine::Vec4{f(in, 0x40), f(in, 0x44), f(in, 0x48), f(in, 0x4c)};
                orb::FxHandle2* hd = orb::fx_handle_alloc2(p8(w(level_of(fx), 0x88)));
                orb::fx_handle_construct_up2(hd, fx, 0, pos, up, parent, joint);
            }
            pop_set();
        }
    }
    const u32 s = find_in_set2(w(entry, 0x1c), set);
    if (!s) return;
    if (kind == -1) {
        const f32 run = f32(f(c, 0x15c)) * 16.0f;
        const f32 vx = f(c, 0xe0), vy = f(c, 0xe4), vz = f(c, 0xe8);
        const f32 r = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy))) / run;
        kind = r < 1.0f / 3.0f ? 0 : (r < 2.0f / 3.0f ? 1 : 2);
    }
    void* b = body(c);
    engine::c26_obj_set_switch2(b, 0, kind);
    engine::c26_obj_play2(b, s);
}

// @gow2 000ba9a8  (GOW1 creature_joint_fx_hash 0xa7e34) creature_joint_fx2 at the joint named by `hash`
void creature_joint_fx_hash2(u8* c, u32 hash, s32 kind) {
    creature_joint_fx2(c, model_find_joint2(ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc))), hash), kind);
}

// @gow2 00056464  (GOW1 0x52334) the level the follow camera state's (0x576c6c) current volume (+0x15c +0x4c +0x18) lives in, its
// +0x88 (the level set it belongs to)
u8* camera_volume_set2() {
    u8* vol = p8(w(p8(w(p8(w(p8(u32(g_follow_vols2.state)), 0x15c)), 0x4c)), 0x18));
    return p8(w(level_of(vol), 0x88));
}

// @gow2 000df224  (GOW1 player_brain_land) the ledge landing: the ledge material's (+0x25c) MaterialFX entry played
// (0xba32c) at the creature's x / z and the ledge's height (+0x250), facing up, with the ledge's set (+0x268)
void hero_ledge_land2(u8* /*effects*/, u8* c) {
    const u32 mat = w(c, 0x25c);
    if (!mat) return;
    auto* entry = static_cast<u8*>(engine::find_named_hash2(w(p8(mat + u32(g_0057685c)), 0), nullptr));
    if (!entry) return;
    creature_land_fx2(entry, c, w(c, 0x268), engine::Vec4{f(c, 0x80), f(c, 0x250), f(c, 0x88), f(c, 0x8c)},
                      engine::Vec4{0.0f, 1.0f, 0.0f, 0.0f});
}

u8* creature_fx_level2(u8* cr);   // 0x681d0 (play_fx2.cpp)

// @gow2 000628c8  (phys actor slot 37 of the base table) the actor's sound with the hash `hash`: in its own level set
// (+0x1bc), else any sound registered under the hash (0x2a935c). Checked against the asm.
u32 phys_actor_sound_base2(u8* a, u32 hash) {
    if (const u32 r = engine::level_find_hash(p8(w(a, 0x1bc)), hash)) return r;
    return engine::hashed_sound_find2(hash);
}

// @gow2 000683b4  (phys actor slot 37) the actor's sound with the hash `hash`: in its own level set (+0x1bc), else in
// the level its effects come from (0x681d0), else for the hash 0x04a18a9d with none of those the set of the level its
// slot-7 object lives in; otherwise any sound registered under the hash (0x2a935c)
u32 phys_actor_sound2(u8* a, u32 hash) {
    if (const u32 r = engine::level_find_hash(p8(w(a, 0x1bc)), hash)) return r;
    u32 set = addr_of(creature_fx_level2(a));
    if (!set && hash == 0x04a18a9du && engine::vcall<u8*>(a, 7)) {
        u8* d = engine::vcall<u8*>(a, 7);
        set = w(level_of(p8(w(d, 4))), 0x88);
    }
    if (set)
        if (const u32 r = engine::level_find_hash(p8(set), hash)) return r;
    return engine::hashed_sound_find2(hash);
}

}  // namespace gowc::game
