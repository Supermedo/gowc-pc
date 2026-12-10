// SuperMedo God of War Collection PC - decompiled GOW2: class 21, the sound set (GOW1 class 24, the sound part
// of src/gow1/engine/level_sets.cpp). GOW2 rearranged the sound settings block (GOW1 SoundSettings 0x6cfe0c,
// GOW2 0x821cd4), starts the groups' fades with their fade times, and adds 16 sound buses (0x821c3c) whose
// levels the set's constructor puts at 1.0.
#include "gow2/engine/level_tables.h"
#include "gow1/engine/level_set.h"
#include "gow1/libm/libm.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/scream.h"
#include "gow1/scream/system.h"
#include "gow1/sound/sound_init.h"
#include "gow1/scream/voice.h"
#include "gow1/scream/volume.h"
#include "gow1/render/view.h"
#include "gow1/engine/frame_registry.h"
#include "gow2/engine/coll2.h"
#include <cmath>

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
extern gowc::u8 g_00821cd4[0x1a4];                   // the sound settings (GOW1 0x6cfe0c) and the words after (to +0x1a0)
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00821cbc;               // class 26's root node
extern gowc::be<gowc::s32> g_00821cc0;               // the pitch offset applied (whole units of +0x180)
extern gowc::be<gowc::u32> g_00821cc4;
extern gowc::be<gowc::u32> g_0056ba4c;               // 1: every group's volume handed to SCREAM again (GOW1 0x52b5c0)
extern gowc::be<gowc::f32> g_0056baf4, g_0056baf8;   // two time scales (1.0)
extern gowc::be<gowc::f32> g_0056baec;               // the frame's step in seconds
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads
// alloc: c26_server_make2 (engine/c26_server2.cpp; GOW2 class 0x15 = GOW1 26, the emitters)
}
namespace gowc::engine { u32 hashed_sound_find2(u32 hash); }   // 0x2a935c (c26_server2.cpp)
namespace gowc::engine { u32 c26_server_emitter_for2(u32 server, u32 sound); }   // 0x2a7a48 (c26_server2.cpp)

namespace gowc::engine {
bool c26_level_can_activate2(ObjClass*, ObjHdr* o);   // 0x2a6fb4 (engine/c26_server2.cpp)
bool c26_level_can_deactivate2(ObjClass*, ObjHdr* o);   // 0x2a6f00 (engine/c26_server2.cpp)
}

namespace gowc::snd {

// the 16 sound buses: a level (x 1024) and a value each
struct SoundBus {
    be<s32> level;   // 0x00
    be<s32> value;   // 0x04
};
SoundBus g_sound_buses[16];   // @gow2 00821c3c

// @gow2 002a336c  the buses of `mask` (bit i = bus i, from bit 0 until no bits are left) get level * 1024 and v
void sound_buses_set(s32 mask, f32 level, s32 v) {
    if (mask == 0) return;
    SoundBus* b = g_sound_buses;
    for (int n = 0; n < 16; ++n, ++b) {
        const bool on = (mask & 1) != 0;
        mask >>= 1;
        if (on) {
            b->value = v;
            b->level = s32(level * 1024.0f);
        }
        if (mask == 0) return;
    }
}

}  // namespace gowc::snd

namespace gowc::engine {
ObjHdr* c26_server_make2(ObjClass*, const ObjDef* def);   // engine/c26_server2.cpp

// the sound settings in GOW2 (0x821cd4): GOW1's fields at other places
struct SoundSettings2 {
    u8 _00[8];
    be<f32> group_volume[15];    // 0x08 the SCREAM groups' volumes (at start: SCREAM's own)
    be<f32> reverb_base;         // 0x44 8000.0
    be<f32> group_applied[16];   // 0x48 the volume last handed to SCREAM
    u8 _88[8];
    be<u32> category_volume[3];  // 0x90 0x400 each
    u8 _9c[0x1c];
    be<u32> manager;             // 0xb8 the class 21 manager
    be<s32> reverb_target;       // 0xbc 8000
    be<s32> reverb_current;      // 0xc0
    struct { be<u32> state; be<f32> t, duration; } fades[15];   // 0xc4
};
GOWC_OFFSET(SoundSettings2, reverb_base, 0x44);
GOWC_OFFSET(SoundSettings2, category_volume, 0x90);
GOWC_OFFSET(SoundSettings2, manager, 0xb8);
GOWC_OFFSET(SoundSettings2, fades, 0xc4);
GOWC_SIZE(SoundSettings2, 0x178);

void level_set_construct2(LevelSet* w, const ObjDef* def, const ObjClassVt* vt);   // level_tables.cpp
ObjClass* make_default_level2(ObjClass* c, u32 id, const ObjClassVt* vt);
void level_base_dtor(ObjClass* c);
void level_base_destroy_self(ObjClass* c);
bool level_base_can_free(ObjClass* c, ObjHdr* o);
ObjHdr* level_base_find_existing(ObjClass*, const ObjDef* def);
void level_server_free(ObjClass* c, ObjHdr* o);

// the sound levels (GOW2 0x516de0)
const ObjClassVt g_sound_level_vt2 = {
    level_base_dtor, level_base_destroy_self, obj_class_slot_2c, level_base_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, GOWC_LEVEL_MAKE_DEF2, obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, c26_server_make2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), engine::c26_level_can_deactivate2,
    engine::c26_level_can_activate2, level_base_find_existing,
};
// @gow2 002a78a0  (GOW1 level_sets.cpp's sound_make_default)
ObjClass* sound_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_sound_level_vt2);
}
// the set (GOW2 0x516d78)
void sound_set_update_all2(ObjClass* c);
// @gow2 002aa0b0 @gow2 002a9a44  (GOW1 0x1b5e08 / 0x1b56d0) the sound set's destructor: the sound system stopped, then
// the class set's (its own table stored first)
void sound_set_dtor2(ObjClass* c) {
    snd::stop_sound_system();
    set_dtor(c);
}
// @gow2 002a9f60  (GOW1 0x1b634c) the same, then freed
void sound_set_destroy_self2(ObjClass* c) {
    sound_set_dtor2(c);
    mem::free_checked(c);
}
// The sound set does not pause with the world: its pause_all / resume_all slots are empty functions on the PS3
// (0x2a6764 / 0x2a6768), not the other sets' world_pause_all, which paused its emitter servers with the game
// so that no emitter was updated while a menu was up (GOW1 issue #15: the menus' own sounds never started)
const ObjClassVt g_sound_set_vt2 = [] {
    ObjClassVt vt = GOWC_LEVEL_SET_VT(sound_set_dtor2, sound_set_destroy_self2, sound_set_update_all2, sound_make_default2);
    vt.pause_all = obj_class_slot_2c;    // 0x30 0x2a6764 (empty)
    vt.resume_all = obj_class_slot_2c;   // 0x34 0x2a6768 (empty)
    return vt;
}();

// each sound group's category (GOW2 0x4be69c, after the fade times; its category_volume index)
constexpr u32 kGroupCategory2[15] = {1, 0, 1, 1, 1, 1, 1, 1, 2, 0, 1, 1, 1, 1, 1};

// each sound group's fade time (seconds; GOW2 0x4be660, GOW1's values)
constexpr f32 kGroupFadeTime2[15] = {0.5f, 0.5f, 0.03f, 0.5f, 0.5f, 0.5f, 0.5f, 0.03f,
                                     0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};

// @gow2 002a7ca8 @gow2 002a6ad4  (class 21 in 0x2b0dcc) GOW1 level_sets.cpp sound_set_construct 0x1b2cc0: child slot 0x15, every
// bus at 1.0, the fades' durations set to the groups' fade times
void sound_set_construct2(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct2(w, def, &g_sound_set_vt2);
    auto* g = reinterpret_cast<SoundSettings2*>(g_00821cd4);
    g->manager = addr_of(w);
    child_slot_assign(0x15);
    snd::sound_buses_set(-1, 1.0f, 0);
    for (s32 range : {1, 2, 3, 7, 8, 0xe}) snd::set_voice_range(range, 0x18, 0x2f);
    g->reverb_current = 0;
    g->reverb_target = 8000;
    g->category_volume[2] = 0x400;
    g->category_volume[0] = 0x400;
    g->category_volume[1] = 0x400;
    for (s32 i = 0; i < 15; ++i) {
        g->group_volume[i] = f32(snd::get_group_volume(i));
        g->fades[i].duration = kGroupFadeTime2[i];
        g->fades[i].state = 0u;
        g->fades[i].t = 0.0f;
    }
    g->reverb_base = 8000.0f;
    for (auto& f : g->group_applied) f = 0.0f;
}

ObjClass* base_level(ObjClass* c);   // src/engine/engine/class_set.cpp
void sound_banks_service2();         // 0x2a8e34 (src/gow2/sound/sound_banks.cpp)

// @gow2 002a66c8  GOW1 c26_reverb_add 0x1aee60: a reverb zone's level (relative to the base, 0x2a66a8) into the
// frame's weighted sum (+0x88) and weight (+0x8c). (The PS3 caller leaves junk in r3; the function does not read it.)
void reverb_add2(s32 level, f32 weight) {
    u8* g = g_00821cd4;
    auto& sum = *reinterpret_cast<be<f32>*>(g + 0x88);
    auto& total = *reinterpret_cast<be<f32>*>(g + 0x8c);
    const s32 base = s32(f32(reinterpret_cast<SoundSettings2*>(g)->reverb_base));
    const f32 w = total;
    sum = std::fmaf(f32(level - base), weight, f32(sum));
    total = weight + w;
}

// ---- the listener

// class 26's root node (GOW1 C26Node, src/engine/engine/c26_node.cpp)
struct ListenerNode2 {
    ObjLink link;      // 0x00
    be<u32> _08;       // 0x08 0x400
    be<u32> owner;     // 0x0c a node (WorldNode) or 0
    Mat4 m[3];         // 0x10 local, world (m[0] in the owner's), m[1]'s inverse
};
GOWC_SIZE(ListenerNode2, 0xd0);

// @gow2 002a3660  a class-5 object's three listener values: +0x78 = 1, +0x7c = a, +0x80 = b
void c5_listener_set2(u8* o, f32 a, f32 b) {
    *reinterpret_cast<be<f32>*>(o + 0x80) = b;
    *reinterpret_cast<be<f32>*>(o + 0x78) = 1.0f;
    *reinterpret_cast<be<f32>*>(o + 0x7c) = a;
}

// @gow2 002a3674  an emitter's +0x98
void emitter_set_98(u8* e, s32 v) { *reinterpret_cast<be<s32>*>(e + 0x98) = v; }

// @gow2 002a5cfc  GOW1 c26_node_update 0x1b163c for the root node: its world matrix (its local one in its owner's)
// and inverse, then a point query at m[0]'s translation (as the PS3 passes it) in sphere table 1 with merged hits.
// Each hit's (group, material) names an object (in the group's level, else by name): a class-5 one takes the
// depth + sum and the scale; a class-1/2 one goes to class 21's server (its slot 0x48), whose emitter for it gets
// (depth + sum) * scale * 1024 at +0x98.
void listener_frame2(ListenerNode2* n) {
    if (u32 owner = n->owner) {
        auto* o = ptr<WorldNode>(owner);
        const Mat4* src = &o->local;
        if (s16(o->joint) != kJointNone) {
            if (u64(o->stamp) != u64(g_xform_stamp)) node_update_world(o, g_xform_stamp);
            src = &o->world;
        }
        Mat4 t;
        render::mat4_mul(&t, &n->m[0], src);
        n->m[1] = t;
    } else {
        n->m[1] = n->m[0];
    }
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, &n->m[1]);
    n->m[2] = inv;
    Vec4 p;
    p.x = f32(n->m[0].m[12]);
    p.y = f32(n->m[0].m[13]);
    p.z = f32(n->m[0].m[14]);
    p.w = f32(n->m[0].m[15]);
    CollHitList2 hits;
    const s32 count = coll_level_point_query2(1, 0, p, 1, &hits);
    for (s32 i = 0; i < count; ++i) {
        const CollHitEntry2& e = hits.e[i];
        u32 obj = level_find_hash(ptr<u8>(u32(e.group)), u32(e.mat_id));
        ObjClass* c21 = obj_class_by_index(0x15);
        const u32 server = c21->vt->slot_48(c21);
        if (obj == 0) obj = engine::hashed_sound_find2(u32(e.mat_id));
        if (obj == 0) continue;
        const u32 type = obj_type(u32(ptr<ObjHdr>(obj)->id));
        if (type == 5) {
            c5_listener_set2(ptr<u8>(obj), f32(e.depth) + f32(e.sum), f32(e.scale));
        } else if (type == 1 || type == 2) {
            if (u32 em = c26_server_emitter_for2(server, obj))
                emitter_set_98(ptr<u8>(em), s32((f32(e.depth) + f32(e.sum)) * f32(e.scale) * 1024.0f));
        }
    }
}

// @gow2 002a94fc  GOW1 sound_set_update_all 0x1b5124, class 21's update_all. New in GOW2 first: a pitch offset
// follows the time scales (1524 per octave of their product, times the globals' +8, at most the globals' +0xc per
// second away from the last), summed in +0x180 and its whole part kept at 0x821cc0; +0x88 / +0x8c and 0x821cc4
// start each frame at 0. Then as GOW1: the tick, the banks, SMPD's frame, the class-26 root's frame (new), the
// default level, the groups' fades and volumes (clamped to 0..0x400), the reverb (the level wanted, plus +0x88 /
// +0x8c when +0x188 is clear and +0x8c is not 0; no playback mode in GOW2), SCREAM's tick (+0x194), the tick's end
void sound_set_update_all2(ObjClass* c) {
    u8* g = g_00821cd4;
    auto wd = [g](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g + off); };
    auto fl = [g](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(g + off); };
    auto* st = reinterpret_cast<SoundSettings2*>(g);
    constexpr u32 kSmpd = 0x534d5044;   // 'SMPD'
    const f32 cents = libm::log_base(f32(g_0056baf8) * f32(g_0056baf4), 0) / libm::log_base(2.0f, 0) * 1524.0f;
    const u8* globals = ptr<u8>(u32(wd(0x17c)));
    const f32 limit = f32(*reinterpret_cast<const be<f32>*>(globals + 0xc)) * f32(g_0056baec);
    f32 d = cents * f32(*reinterpret_cast<const be<f32>*>(globals + 8)) - f32(s32(g_00821cc0));
    if (!(d > -limit)) d = -limit;
    if (!(d < limit)) d = limit;
    const f32 acc = d + f32(fl(0x180));
    wd(0x8c) = 0u;
    wd(0x88) = 0u;
    g_00821cc4 = 0u;
    u32 tick = u32(wd(0x184)) + 1;
    wd(0x184) = tick;
    fl(0x180) = acc;
    g_00821cc0 = s32(acc);
    if (tick > 0xff) wd(0x184) = 1u;
    sound_banks_service2();
    wd(0x9c) = u32(snd::plugin_call5(kSmpd, 0x1a, u32(s32(wd(0x184))), 0, 0, 0, 0));   // 0x428c2c
    snd::plugin_call5(kSmpd, 2, u32(s32(render::g_video.frame)), 0, 0, 0, 0);
    listener_frame2(ptr<ListenerNode2>(u32(g_00821cbc)));
    ObjClass* base = base_level(c);
    base->vt->update_all(base);
    u32 done = 0;
    for (u32 i = 0; i < 15; ++i) {
        auto& f = st->fades[i];
        const f32 step = g_0056baec;
        bool changed = false;
        const u32 s0 = f.state;
        if (s0 == 1) {
            const f32 t = step + f32(f.t);
            f.t = t;
            changed = true;
            if (t >= f32(f.duration)) {
                done |= s0 << i;
                f.t = f32(f.duration);
                f.state = 2u;
            }
        } else if (s0 == 3) {
            const f32 t = f32(f.t) - step;
            f.t = t;
            changed = true;
            if (t <= 0.0f) {
                f.t = 0.0f;
                f.state = 0u;
            }
        }
        const f32 want = st->group_volume[i];
        if (f32(st->group_applied[i]) == want && u32(g_0056ba4c) == 0 && !changed) continue;
        st->group_applied[i] = want;
        const s32 scaled = (s32(want) * s32(u32(st->category_volume[kGroupCategory2[i]]))) >> 10;
        const f32 k = 1.0f - f32(f.t) / f32(f.duration);
        s32 vol = s32(f32(scaled) * k);
        if (vol <= 0) vol = 0;
        else if (vol > 0x3ff) vol = 0x400;
        snd::set_group_volume(s32(i), vol);
    }
    if (done) {
        snd::plugin_call5(kSmpd, 0x10, 1, done, 0, 0, 0);
        wd(0xa4) = u32(wd(0xa4)) | done;
    }
    g_0056ba4c = 0u;
    st->reverb_target = s32(f32(st->reverb_base));   // 0x2a66a8
    if (u32(wd(0x188)) == 0 && f32(fl(0x8c)) != 0.0f)
        st->reverb_target = s32(st->reverb_target) + s32(f32(fl(0x88)) / f32(fl(0x8c)));
    if (u32(wd(0xa4)) == 0 && s32(st->reverb_current) != s32(st->reverb_target)) {
        sound::set_reverb_level(s32(st->reverb_target));
        st->reverb_current = s32(st->reverb_target);
    }
    wd(0x194) = u32(snd::get_tick());
    const u32 t = wd(0x184);
    wd(0x1a0) = t;
    const u32 r = u32(snd::plugin_call5(kSmpd, 0x1a, u32(s32(t)), 0, 0, 0, 0));
    wd(0x9c) = 0u;   // 0x428c38
    wd(0xa0) = r;
    const u32 pressed = u32(*reinterpret_cast<be<u32>*>(g_00822544 + 0xa4)) &
                        ~u32(*reinterpret_cast<be<u32>*>(g_00822544 + 0xa8));
    if ((pressed & 0x100) || (pressed & 0x800)) snd::plugin_call5(kSmpd, 0x12, 0, 0, 0, 0, 0);
}

}  // namespace gowc::engine
