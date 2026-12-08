// SuperMedo God of War Collection PC - decompiled GOW2: the "Breakable" behaviour (create 0xf8054, enter 0xf7ed0;
// states 0x3a8250..0x3a8bc8) and its break-state record (0x54418..0x54efc). Same shape as GOW1's
// (src/gow1/game/breakable.cpp): a record of 0x34 bytes at +4, a root state +0x38 and five child states from +0x3c;
// the record differs: GOW2 keeps the "always on" byte at +0x2d, the Brkb entry is found by name hash, its +0x28 is
// a half float from the entry (+0x10), and the saved broken entries are 0x10-byte objects of the entity pools' [7].
#include <bit>
#include <cmath>
#include "gow1/core/behavior_types.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/object.h"
#include "gow1/engine/model.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"
#include "engine/game/obj_handles.h"
#include "gow2/engine/dyna_desc.h"
#include <cstring>
#include "gow2/game/saved_objs2.h"

extern "C" {
extern gowc::u8 g_0058cc18[];              // Breakable's type object (its dyna descriptor at +4, "hfsmBreakable")
extern gowc::be<gowc::u32> g_007eec74[];   // the child-list slot of each class
extern gowc::be<gowc::u32> g_005752dc;     // set: everything always on (GOW1 g_script_entity_lists._f8)
extern gowc::be<gowc::u32> g_0057667c;     // set: the wad's instances are being prefilled
extern gowc::be<gowc::u32> g_00575200[15]; // the entity pools: [7] the saved broken entries
extern gowc::bep<void> g_00577518;         // the object handle table (GOW1 g_0053a6b4)
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00576c68;     // the falling pieces' pool (GOW1 break_piece_free's)
extern gowc::be<gowc::u32> g_00577968;     // the player
extern gowc::u8 g_0058b934[];              // the stats block (+0x50, +0x54 the counts shown)
// not decompiled yet (GOW2)
}
namespace gowc::game { void player_combo_reward2(gowc::u8* p, gowc::u8* reward); }   // 0x8fc8c (hero_stats2.cpp)
extern "C" {
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[]; // the time-scale groups' rates
// the saved broken entry's table 0x512140


}
namespace gowc::orb { void orb_emitter_spawn2(gowc::u8* em, gowc::u8* from, gowc::engine::Vec4 at, gowc::engine::Vec4 to, gowc::u32 no_weapon); }   // 0xc5c04 (orb2.cpp)
namespace gowc::game { gowc::s32 combat_collision_report2(); }   // 0xeed64 (combat_contact2.cpp)
namespace gowc::game { void handle_release2(gowc::u32 t, gowc::u32 handle); }   // 0x7240c (creature2.cpp)

namespace gowc::platform { void trophy_unlock(gowc::s32 id); }   // 0x148340
namespace gowc::mem { Heap* heap_of(u32 addr); }   // 0x2624fc

namespace gowc::engine {
void* find_named2(const char* name, u8* level);            // 0x23301c (named_find.cpp)
void* find_named_hash2(u32 hash, u8* level);               // 0x232f44 (named_find.cpp)
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);                     // 0xf901c (listener_base.cpp)
void anim_player_seek2(void* anim, f32 time);              // 0x20e36c (class3_track2.cpp)
extern const BehaviourVt k_behaviour_base_vt2;             // 0x5122c8 (chest2.cpp)
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void instance_deactivate_children2(Instance* in);          // 0x24d7e0 (instance2.cpp)
void instance_def_release2(Instance* in);                  // 0x24ea98 (instance_put2.cpp)
void instance_detach2(Instance* in, Instance* child, u32 keep);   // 0x24d574 (instance_put2.cpp)
}  // namespace gowc::engine

namespace gowc::foe {
void enemy1_exit_none(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);   // 0x3add70
void enemy1_child_exit(engine::HfsmState*, engine::HfsmState*, engine::Hfsm*, engine::HfsmMsg*);  // 0x3add7c
}  // namespace gowc::foe

namespace gowc::game {
struct SavedObj;
void saved_obj_save2(SavedObj* o);   // 0x39bb30 (save_stream2.cpp)
void saved_obj_load2(SavedObj* o);   // 0x39ba8c (save_stream2.cpp)
u32 coll_obj_set_query2(const be<u32>* q);                      // 0x22f7f0 (creature2.cpp)
u8* visited_record_of2(u32 level);                              // 0xf4648 (script_spawn2.cpp)
void c13_part_set_alpha2(engine::C13Part* o, f32 alpha);        // 0x27c620 (creature2.cpp)
void instance_children_switch2(engine::Instance* in, u32 mode, u32 cls, u32 kind);   // 0x1e924 (script_handlers2.cpp)
struct LevelScriptObj;
LevelScriptObj* script_instance_handler2(u8* in);
s32 spawn_handler_count_reached2(u8* h);   // 0x1df44 (act_level_obj2.cpp)               // 0x22e18 (script_spawn2.cpp)
u32 script_instance_remove2(engine::Instance* in);              // 0x207d0 (script_spawn2.cpp)
u32 script_instance_release2(engine::Instance* in);             // 0x20c90 (script_spawn2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)
void stat_add2(u32 which, s32 n);                               // 0xce150 (rage_titans2.cpp)
void break_record_shatter2(u8* r);                              // 0x553bc (below)
u32 script_instance_end2(engine::Instance* in);                 // 0x20e44 (script_spawn2.cpp)
void saved_broken_add2(u8* in);                                 // 0xf5600 (below)
u8* level_perm_or_innermost2();                                 // 0x40cbc (level_system.cpp)

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
template <class R = void, class... A>
R vcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}
// the object of the instance's first child of class `cls` (its list slot from g_007eec74), or null
u8* child_of(u8* in, u32 cls) {
    const u32 link = w(in, 0xb8 + u32(g_007eec74[cls]) * 4);
    return link ? p8(link - 0x14) : nullptr;
}
// fctidz, the low word
u32 to_s64_low2(f32 v) {
    if (!(v == v) || v <= -9.2233720e18f) return 0u;
    if (v >= 9.2233720e18f) return 0xffffffffu;
    return u32(u64(s64(v)));
}
u8* level_of(u8* in) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    return static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in)));
}
u16 node_id(u8* in) { return at<be<u16>>(p8(w(in, 0x1c)), 0x20); }
// a class's table slot on one of its objects (the class by the object's +2 index)
void class_slot(u8* o, u32 slot) {
    engine::ObjClass* c = engine::obj_class_by_index(at<be<u16>>(o, 2));
    reinterpret_cast<void (*)(engine::ObjClass*, u8*)>(reinterpret_cast<const VFn*>(c->vt.get())[slot / 4])(c, o);
}
const VFn k_saved_broken_vt2[] = {reinterpret_cast<VFn>(gowc::game::saved_obj_dtor2), reinterpret_cast<VFn>(gowc::game::saved_broken_destroy2), reinterpret_cast<VFn>(gowc::game::saved_broken_kind2), reinterpret_cast<VFn>(gowc::game::saved_data_offset_c2), reinterpret_cast<VFn>(gowc::game::saved_broken_data_size2),
                                  reinterpret_cast<VFn>(gowc::game::saved_obj_none_a2), reinterpret_cast<VFn>(gowc::game::saved_obj_none_b2), reinterpret_cast<VFn>(saved_obj_save2), reinterpret_cast<VFn>(saved_obj_load2), nullptr};   // 0x512140
}  // namespace

// ---- the model part's bounding spheres (GOW2, on the part object (its link - 0x14): count +0xe4, spheres of 0x14 from
// +0x128: +4 radius, +8 x y z; the model data's at +0xe8)

// @gow2 00053c90  GOW1 instance_bound_radius 0x4e650: the largest sphere radius (0 without a model part)
f32 instance_bound_radius2(u8* in) {
    f32 r = 0.0f;
    u8* m = child_of(in, 15);
    if (!m) return r;
    const s32 n = s32(u32(w(m, 0xe4)));
    for (s32 i = 0; i < n; ++i) {
        const f32 v = f(m, 0x12c + i * 0x14);
        if (r <= v) r = v;
    }
    return r;
}

// @gow2 00053d08  GOW1 instance_bound_sphere 0x4e6c8: the first sphere (x, y, z, radius); the model data's own when
// its flags (+0xc, half) have bit 0x10
void instance_bound_sphere2(be<f32>* out, u8* in) {
    u8* m = child_of(in, 15);
    if (!m) {
        out[3] = 0.0f;
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        return;
    }
    u8* s = m + 0x128;
    u8* data = p8(w(p8(w(m, 0xe8)), 0));
    if (at<be<u16>>(data, 0xc) & 0x10) s = data + (u32(at<be<u16>>(data, 8)) + 5) * 4 + 4;
    out[3] = f32(f(s, 4));
    out[0] = f32(f(s, 8));
    out[1] = f32(f(s, 0xc));
    out[2] = f32(f(s, 0x10));
}

// @gow2 0027c540  GOW1 c13_part_reset_colours 0x187100: every mesh colour (and each of its layers') back to white,
// unless the part is flagged 0x1800
void c13_part_reset_colours2(u8* p) {
    if (u32(w(p, 0xc4)) & 0x1800) return;   // (the low word of the 64-bit flags +0xc0)
    u8* d = p8(w(p, 0xd0));
    const s32 n = s32(u32(w(d, 4)));
    for (s32 i = 0; i < n; ++i) {
        u8* m = p8(w(p8(w(p8(w(p, 0xd0)), 8)), i * 4));
        f(m, 0x1c) = 1.0f;
        f(m, 0x10) = 1.0f;
        f(m, 0x14) = 1.0f;
        f(m, 0x18) = 1.0f;
        const s32 k = s8(m[0x40]);
        for (s32 j = 0; j < k; ++j) {
            u8* l = p8(w(m, 0x54 + j * 4));
            f(l, 0x20) = 1.0f;
            f(l, 0x14) = 1.0f;
            f(l, 0x18) = 1.0f;
            f(l, 0x1c) = 1.0f;
            u8* c = p8(w(l, 0x10));
            f(c, 0xc) = 1.0f;
            f(c, 0) = 1.0f;
            f(c, 4) = 1.0f;
            f(c, 8) = 1.0f;
        }
    }
}

// ---- the saved broken entries (list +0x48 of the level's visited record; 0x10 bytes: +4 node, +0xc node id)

// @gow2 00019764  GOW1 0x19ea0: one from the entity pools' [7] (the size is not used)
void* saved_broken_alloc2(u32) { return mem::pool_alloc(ptr<mem::Pool>(u32(g_00575200[7]))); }

// @gow2 000f56d4  GOW1 saved_broken_take 0xdc190: the instance's entry taken out of its level's record and deleted;
// 1 when it had one
u32 saved_broken_take2(u8* in) {
    u8* r = visited_record_of2(w(level_of(in), 0x88));
    if (!r) return 0;
    u8* head = r + 0x48;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* o = n ? p8(n - 4) : nullptr;
        if (at<be<u16>>(o, 0xc) != node_id(in)) continue;
        const u32 prev = w(o, 8);
        const u32 next = w(o, 4);
        w(p8(prev), 0) = next;
        w(o, 4) = 0u;
        w(p8(next), 4) = prev;
        w(o, 8) = 0u;
        vcall(o, 1);
        return 1;
    }
    return 0;
}

// @gow2 000f5600  GOW1 saved_broken_add 0xdc90c: an entry for the instance added at the end of its level's record
void saved_broken_add2(u8* in) {
    u8* r = visited_record_of2(w(level_of(in), 0x88));
    if (!r) return;
    const u16 id = node_id(in);
    auto* o = static_cast<u8*>(saved_broken_alloc2(0x10));
    w(o, 8) = 0u;
    w(o, 4) = 0u;
    saved_obj_dtor2(o);   // (the base table 0x5112f0 first, as the PS3 does; replaced at once)
    at<be<u16>>(o, 0xc) = id;
    w(o, 0) = addr_of(k_saved_broken_vt2);
    const u32 tail = w(r, 0x4c);
    w(o, 4) = addr_of(r + 0x48);
    w(r, 0x4c) = addr_of(o + 4);
    w(o, 8) = tail;
    w(p8(tail), 0) = addr_of(o + 4);
}

// ---- the record (Breakable +4)

// @gow2 00054618 @gow2 00054590  GOW1 break_record_init 0x4f4f0: class 1's current object loses bit 0 of its flags (+0xf0); no
// template, owner, pieces; "always on" (+0x2d) when everything is or the wad is being prefilled
void break_record_init2(u8* r) {
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    u8* mgr = reinterpret_cast<u8*>(c1);
    if (u8* cur = p8(w(mgr, 0xd8 + s32(s8(mgr[0x118])) * 4))) at<be<u16>>(cur, 0xf0) = at<be<u16>>(cur, 0xf0) & 0xfffe;
    const u8 on = (u32(g_005752dc) != 0 || u32(g_0057667c) != 0) ? 1 : 0;
    w(r, 0x18) = 0u;
    r[0x2d] = on;
    w(r, 0x1c) = 0u;
    w(r, 0x30) = 0u;
    w(r, 0x14) = 0u;
    w(r, 0x20) = 0u;
}

// @gow2 000546a0  GOW1 break_record_start 0x4ef38: the record set up for the HFSM's instance and the Brkb entry named
// by `hash` ("BRK_Default" when none): its bounding sphere, a kind 2 handle, the entry's +0x10 half float in +0x28;
// one its level's record kept as broken stays broken (+0x2c); otherwise its animation back at 0, the first intact
// piece (class 17) active, the actor collision handler on it, its model part's colours and alpha reset
void break_record_start2(u8* r, engine::Hfsm* h, u32 hash) {
    u8* in = p8(w(h, 0x1c));
    w(r, 0x1c) = addr_of(in);
    w(in, 0xec) = u32(w(in, 0xec)) | 0x80100000u;
    auto* t = static_cast<u8*>(engine::find_named_hash2(hash, nullptr));
    if (!t) t = static_cast<u8*>(engine::find_named2("BRK_Default", nullptr));
    w(r, 0x18) = addr_of(t);
    instance_bound_sphere2(&f(r, 0), in);
    f(r, 0x10) = instance_bound_radius2(in);
    be<u32> handle;
    engine::obj_handle_create(&handle, static_cast<engine::HandleTable*>(g_00577518.get()),
                              reinterpret_cast<engine::Instance*>(in), r, 2);
    w(r, 0x20) = 0u;
    const u32 hf = at<be<u16>>(t, 0x10);
    const u32 bits = ((hf & 0x8000u) << 16) | ((hf & 0x7fffu) << 13);
    f32 v;
    std::memcpy(&v, &bits, 4);
    const u32 two_m112 = 0x07800000u;
    f32 scale;
    std::memcpy(&scale, &two_m112, 4);
    r[0x2c] = 0;
    f(r, 0x24) = 0.0f;
    f(r, 0x28) = v / scale;
    if (t[0x16] == 0 && r[0x2d] == 0 && saved_broken_take2(in)) {
        r[0x2c] = 1;
        saved_broken_add2(in);
        return;
    }
    if (u8* anim = child_of(in, 3)) {
        engine::anim_player_seek2(anim, 0.0f);
        f(anim, 0x2c) = 0.0f;
        if (at<be<u16>>(anim, 4) & 4) class_slot(anim, 0x20);
    }
    for (u32 link = w(in, 0xb8 + u32(g_007eec74[16]) * 4); link; link = w(p8(link), 0)) {
        u8* o = p8(link - 0x14);
        w(r, 0x20) = addr_of(o);
        if (vcall<s32>(p8(w(o, 0x44)), 2) == 0) break;
        w(r, 0x20) = 0u;
    }
    u8* piece = p8(w(r, 0x20));   // (the PS3 code assumes one was found)
    if (!(at<be<u16>>(piece, 4) & 4)) class_slot(piece, 0x18);
    be<u32> q[9] = {};
    q[0] = 0x303u;
    q[2] = u32(reinterpret_cast<uintptr_t>(&game::combat_collision_report2));   // (the PS3 stores its descriptor 0x51eae8)
    q[5] = addr_of(in);
    q[7] = addr_of(r);
    coll_obj_set_query2(q);
    if (u8* p = child_of(in, 15)) {
        c13_part_reset_colours2(p);
        c13_part_set_alpha2(reinterpret_cast<engine::C13Part*>(p), 1.0f);
    }
    w(in, 0xf8) = 0xffffffffu;
}

// @gow2 00054418  GOW1 break_piece_free 0x4ed70: the falling pieces back to their pool
void break_pieces_free2(u32 p) { mem::pool_free(ptr<mem::Pool>(u32(g_00576c68)), ptr<void>(p)); }

// @gow2 00054efc @gow2 00054448  GOW1 break_record_release 0x4f53c: the falling pieces freed; the instance's first kind 2 handle let
// go and its +0xec bit 0x100000 cleared
void break_record_release2(u8* r) {
    if (u32 p = w(r, 0x14)) {
        break_pieces_free2(p);
        w(r, 0x14) = 0u;
    }
    u8* in = p8(w(r, 0x1c));
    if (!in) return;
    if (u8* ring = p8(w(in, 0xf4))) {
        for (u32 n = w(ring, 0); n != addr_of(ring); n = w(p8(n), 0)) {
            const u32 hd = w(p8(n), 8);
            if ((hd & 0xe0000000u) != 0x40000000u) continue;
            if (hd) {
                handle_release2(addr_of(g_00577518.get()), hd);
                in = p8(w(r, 0x1c));
            }
            break;
        }
    }
    w(in, 0xec) = u32(w(in, 0xec)) & ~0x100000u;
    w(r, 0x1c) = 0u;
}

// @gow2 001489e4  the breaking trophy (16) once more than 29 things were broken (statistics 0x14 + 0x15)
void breaks_trophy_check2(s32 n) {
    if (n > 0x1d) platform::trophy_unlock(0x10);
}

namespace {
// a self-relative word of the Brkb entry (0: none)
u8* rel_at(u8* t, u32 off) {
    const u32 v = w(t, off);
    return v ? p8(addr_of(t) + off + v) : nullptr;
}
// the object handle table's entry of `h` when it still holds it
u8* live_entry(u32 h) {
    u8* e = p8(u32(addr_of(g_00577518.get())) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? e : nullptr;
}
engine::ObjClass* msg_sys() { return engine::obj_class_by_index(19); }
void post_word(u8* in, u16 type, u32 a) {
    engine::InstanceEvent m{};
    m.type = type;
    m.a = a;
    engine::message_post2(msg_sys(), in, &m);
}
}  // namespace

// @gow2 00053db4  GOW1 instance_bound_radius_set 0x4e774: every sphere of the model part gets radius r
void instance_bound_radius_set2(u8* in, f32 r) {
    u8* m = child_of(in, 15);
    if (!m) return;
    for (s32 i = 0; i < s32(u32(w(m, 0xe4))); ++i) f(m, 0x12c + i * 0x14) = r;
}

// @gow2 00053e1c  GOW1 instance_bound_sphere_set 0x4e7dc: the first sphere (the model data's own when its flags have
// 0x10) set to c (w the radius)
void instance_bound_sphere_set2(u8* in, engine::Vec4 c) {
    u8* m = child_of(in, 15);
    if (!m) return;
    u8* s = m + 0x128;
    u8* data = p8(w(p8(w(m, 0xe8)), 0));
    if (at<be<u16>>(data, 0xc) & 0x10) s = data + (u32(at<be<u16>>(data, 8)) + 5) * 4 + 4;
    f(s, 4) = f32(c.w);
    f(s, 8) = f32(c.x);
    f(s, 0xc) = f32(c.y);
    f(s, 0x10) = f32(c.z);
}

// @gow2 00054084  GOW1 break_record_hit 0x4eafc (GOW2's Brkb entry: self-relative emitter / heavy emitter (+0, +4)
// and reward / heavy reward (+8, +0xc), +0x16 the kind): `damage` off the health (+0x28), the scripts told (event
// 0x40f: the damage and the health left). At 0 the instance hears 0x3f1 (word 1); the emitter gives orbs at its
// place unless the handler that spawned it (a kind 0 handle at +0x30) already has its count; the reward goes to the
// player; a kind 1 entry counts a broken object (stat 0x14, heavy 0x15) and the stats are shown
void break_record_hit2(u8* r, f32 damage, s32 heavy) {
    const f32 hp = f32(f(r, 0x28)) - damage;
    f(r, 0x28) = hp;
    script_event_post2(0x40f, to_s64_low2(damage), to_s64_low2(hp), 0, w(r, 0x1c));
    if (f32(f(r, 0x28)) > 0.0f) return;
    u8* in = p8(w(r, 0x1c));
    post_word(in, 0x3f1, 1);
    u8* t = p8(w(r, 0x18));
    if (u8* em = rel_at(t, heavy ? 4 : 0)) {
        bool skip = false;
        const u32 h = w(r, 0x30);
        if (!(h & 0xe0000000u)) {
            if (u8* e = live_entry(h)) {
                if (u8* obj = p8(w(e, 8))) {
                    if (u8* hd = reinterpret_cast<u8*>(script_instance_handler2(p8(w(obj, 4)))))
                        skip = spawn_handler_count_reached2(hd) != 0;
                }
            }
        }
        if (!skip) {
            engine::Mat4 m;
            engine::instance_model_matrix(&m, reinterpret_cast<engine::Instance*>(in));
            const engine::Vec4 at{m.m[12], m.m[13], m.m[14], m.m[15]};
            gowc::orb::orb_emitter_spawn2(em, in, at, at, 0);
        }
        t = p8(w(r, 0x18));
    }
    if (u8* rw = rel_at(t, heavy ? 0xc : 8)) {
        if (u32 pl = u32(g_00577968)) {
            gowc::game::player_combo_reward2(p8(pl), rw);
            t = p8(w(r, 0x18));
        }
    }
    if (t[0x16] != 1) return;
    stat_add2(heavy ? 0x15 : 0x14, 1);
    breaks_trophy_check2(s32(u32(w(g_0058b934, 0x50)) + u32(w(g_0058b934, 0x54))));
}

namespace {
f32 half_at(u8* t, u32 off);   // below
}  // namespace
u8* move_hit_event2(u8* m, u32 vh, s32 kind, s32* out, s32 tied);   // 0xe6188 (combat_contact2.cpp)
void move_note_hit2(u8* m, u32 vh, const u8* e, s32 r);             // 0xe33c8
void move_count_hit2(u8* m);                                        // 0xe3448

// @gow2 00054ca0  (GOW1 breakable_attacked 0x4f6bc) the breakable hit by an attacker (combat contact on a kind-2
// handle owner): unless the attacker has no move player (+0x1c0) or is the breakable's own instance owner (+0xb0),
// each of its playing moves (the list at +0x1c0 +0xa8, the move at a node's +8) is looked up against the
// breakable's first 0x40000000 handle (0 when none); the first hit entry found deals its damage (a half float at
// +0x16) and is noted (counted when the Brkb entry's +0x17 has bit 2). GOW2 drops GOW1's fast-body break; instead an
// attacker with flag 0x200000 (+0x16c) that takes the health from above 0 to below it raises statistic 10. Always 0xb.
u32 breakable_attacked2(u8* r, u8* attacker, s32 kind) {
    u8* player = p8(w(attacker, 0x1c0));
    if (!player) return 0xb;
    u8* owner = p8(w(r, 0x1c));
    if (w(owner, 0xb0) == w(attacker, 4)) return 0xb;
    const f32 before = f(r, 0x28);
    u32 victim = 0;
    if (const u32 head = w(owner, 0xf4)) {
        for (u32 n = w(p8(head), 0); n != head; n = w(p8(n), 0)) {
            if ((u32(w(p8(n), 8)) & 0xe0000000u) == 0x40000000u) {
                victim = w(p8(n), 8);
                break;
            }
        }
    }
    u8* list = player + 0xa8;
    for (u32 n = w(list, 0); n != addr_of(list); n = w(p8(n), 0)) {
        u8* move = p8(w(p8(n), 8));
        s32 step = 0;
        const u8* e = move_hit_event2(move, victim, kind, &step, 0);
        if (!e) continue;
        break_record_hit2(r, half_at(const_cast<u8*>(e), 0x16), 0);
        move_note_hit2(move, victim, e, step);
        if (p8(w(r, 0x18))[0x17] & 2) move_count_hit2(move);
        break;
    }
    if ((u32(w(attacker, 0x16c)) & 0x200000u) && before > 0.0f && f32(f(r, 0x28)) < 0.0f) stat_add2(10, 1);
    return 0xb;
}

// @gow2 00054a50  GOW1 break_record_finish 0x4f8f4: the pieces freed; unless the instance was a script one (removed
// at once), the scripts let it go (0x20c90), then by the Brkb entry's kind (+0x16): 1 and 2 put the bounding spheres
// back and let the instance's definition go, 3 also first deactivates and destroys its class 4 objects, any other
// deactivates its children
void break_record_finish2(u8* r) {
    if (u32 p = w(r, 0x14)) {
        break_pieces_free2(p);
        w(r, 0x14) = 0u;
    }
    if (script_instance_remove2(reinterpret_cast<engine::Instance*>(p8(w(r, 0x1c))))) return;
    script_instance_release2(reinterpret_cast<engine::Instance*>(p8(w(r, 0x1c))));
    const u8 kind = p8(w(r, 0x18))[0x16];
    if (kind == 3) {
        u8* in = p8(w(r, 0x1c));
        for (u32 link = w(in, 0xb8 + u32(g_007eec74[4]) * 4); link;) {
            u8* o = p8(link - 0x14);
            link = w(p8(link), 0);
            if (at<be<u16>>(o, 4) & 4) class_slot(o, 0x20);
            class_slot(o, 0x24);
        }
    } else if (kind < 1 || kind > 2) {
        engine::instance_deactivate_children2(reinterpret_cast<engine::Instance*>(p8(w(r, 0x1c))));
        return;
    }
    u8* in = p8(w(r, 0x1c));
    instance_bound_radius_set2(in, f(r, 0x10));
    instance_bound_sphere_set2(p8(w(r, 0x1c)), engine::Vec4{f(r, 0), f(r, 4), f(r, 8), f(r, 0xc)});
    engine::instance_def_release2(reinterpret_cast<engine::Instance*>(p8(w(r, 0x1c))));
}

}  // namespace gowc::game

namespace gowc::engine {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
u16 msg_id(const HfsmMsg* m) { return at<be<u16>>(const_cast<HfsmMsg*>(m), 0); }
// the GOW2 HFSM: owner +0x1c, behaviour +0x2c, current state +0x30
u8* hfsm_behaviour(Hfsm* h) { return ptr<u8>(u32(at<be<u32>>(h, 0x2c))); }
HfsmState* hfsm_state(Hfsm* h) { return ptr<HfsmState>(u32(at<be<u32>>(h, 0x30))); }

struct Breakable2 : Behaviour {
    u8 rec[0x34];                 // 0x04 the record
    HfsmState root;               // 0x38
    HfsmChildState states[5];     // 0x3c the first one is entered
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Breakable2, root, 0x38);
GOWC_OFFSET(Breakable2, states, 0x3c);
#pragma clang diagnostic pop
GOWC_SIZE(Breakable2, 0x64);
}  // namespace

// @gow2 003a8468  GOW1 breakable_root_handle 0x362758: message 0x415 sets the record's +0x30 from its word
HfsmState* breakable_root_handle2(HfsmState*, Hfsm* h, HfsmMsg* msg) {
    if (msg_id(msg) != 0x415) return nullptr;
    at<be<u32>>(hfsm_behaviour(h), 0x34) = u32(at<be<u32>>(msg, 4));
    return nullptr;
}

// @gow2 003a8bc8  GOW1 breakable_wait_handle 0x362e2c: on 0x7c, or on a frame (0x64) once the instance is active,
// the record is started from the behaviour's data and the second state follows; the rest goes to the root
HfsmState* breakable_wait_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* b = hfsm_behaviour(h);
    const u16 id = msg_id(msg);
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    const bool active = id == 100 && (at<be<u16>>(ptr<u8>(u32(at<be<u32>>(h, 0x1c))), 4) & 4);
    if (id != 0x7c && !active) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = hfsm_state(h);
    cur->vt->exit(cur, self, h, msg);
    const u32 hash = *reinterpret_cast<be<u32>*>(push_pull_data(h));
    game::break_record_start2(b + 4, h, hash);
    return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(parent) + 0xc);
}

namespace {
HfsmState* parent_of(HfsmState* self) { return static_cast<HfsmChildState*>(self)->parent.get(); }
HfsmState* sibling2(HfsmState* self, u32 off) { return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(parent_of(self)) + off); }
HfsmState* to_parent2(HfsmState* self, Hfsm* h, HfsmMsg* msg) { HfsmState* p = parent_of(self); return p->vt->handle(p, h, msg); }
void leave2(HfsmState* self, Hfsm* h, HfsmMsg* msg) { HfsmState* cur = hfsm_state(h); cur->vt->exit(cur, self, h, msg); }
}  // namespace

// @gow2 003a8614  GOW1 breakable_ready_handle 0x362904: on a frame one that came back broken (+0x2c) finishes (fifth
// state), else on to the third (GOW2's "can be hit" notice is empty, 0x53c8c); 0x3f7 finishes it
HfsmState* breakable_ready_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* r = hfsm_behaviour(h) + 4;
    const u16 id = msg_id(msg);
    if (id == 0x64) {
        leave2(self, h, msg);
        if (r[0x2c]) {
            game::break_record_finish2(r);
            return sibling2(self, 0x24);
        }
        return sibling2(self, 0x14);
    }
    if (id == 0x3f7) {
        leave2(self, h, msg);
        game::break_record_finish2(r);
        return sibling2(self, 0x24);
    }
    return to_parent2(self, h, msg);
}

}  // namespace gowc::engine
namespace gowc::game {
// @gow2 000543a8  GOW1 break_piece_pool_make 0x4ee58: the falling pieces' pool (0xc10-byte blocks, 4 to a chunk) in
// the permanent / innermost level's heap (+0x9c) when there is none
void break_piece_pool_make2() {
    if (u32(g_00576c68)) return;
    u8* lvl = level_perm_or_innermost2();
    g_00576c68 = addr_of(mem::pool_create(ptr<mem::Heap>(u32(w(lvl, 0x9c))), 0xc10, 4, 0, 0x10));
}

// @gow2 00054520  GOW1 break_piece_alloc 0x4eec8: a block from the pieces' pool (made first when needed)
u8* break_piece_alloc2() {
    if (!u32(g_00576c68)) break_piece_pool_make2();
    return static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_00576c68))));
}

// @gow2 00054fd4 @gow2 000551c8  GOW1 break_pieces_init 0x4fb20: one piece (0x30 bytes: place, speed, local matrix pointer, joint,
// 9.82, flags 1) for each leaf joint from the root joint's first child on, at its joint's world place, still; the
// count at +0xc00. GOW2 model offsets: +0x5c joints (0x10 each, child at +4), +0x60 count, +0x8a root
void break_pieces_init2(u8* ps, u8* in) {
    u8* m = p8(w(in, 0xfc));
    w(ps, 0xc00) = 0u;
    const s32 n = u16(at<be<u16>>(m, 0x60));
    u8* joints = p8(w(m, 0x5c));
    for (s32 j = s16(at<be<s16>>(joints + u32(u16(at<be<u16>>(m, 0x8a))) * 16, 4)); j < n; ++j) {
        if (s16(at<be<s16>>(joints + j * 16, 4)) != -1) continue;
        u8* p = ps + s32(u32(w(ps, 0xc00))) * 0x30;
        auto* model = reinterpret_cast<engine::Model*>(m);
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        u8* wm = p8(w(m, 0x54) + j * 0x40);
        f(p, 4) = f(wm, 0x34);
        f(p, 0) = f(wm, 0x30);
        f(p, 8) = f(wm, 0x38);
        f(p, 0xc) = f(wm, 0x3c);
        f(p, 0x1c) = 1.0f;
        w(p, 0x10) = 0u;
        w(p, 0x14) = 0u;
        w(p, 0x18) = 0u;
        w(p, 0x20) = w(m, 0x50) + j * 0x40;
        w(p, 0x24) = u32(j);
        w(p, 0x2c) = 1u;
        f(p, 0x28) = 9.82f;
        w(ps, 0xc00) = u32(w(ps, 0xc00)) + 1;
    }
}

// @gow2 000553bc  GOW1 break_record_shatter 0x4fd14: it breaks. The instance's first kind 2 handle let go and its +0xec
// bit 0x100000 cleared; broken (+0x2c); one of a level kept (Brkb kind +0x16 0) not always on (+0x2d) goes on the level's
// record of broken ones. No more hits reach it; its intact piece (+0x20) goes; a kind 3 one hanging under a parent comes
// off it where it is; its script instance ends; its animation from 0 at full speed (+0x2c); it hears 0x3fa; with the
// Brkb flag (+0x17 bit 0) and an animation its leaf joints fall as pieces (while the pool has room)
void break_record_shatter2(u8* r) {
    u8* in = p8(w(r, 0x1c));
    u32 hd = 0;
    if (u8* ring = p8(w(in, 0xf4))) {
        for (u32 n = w(ring, 0); n != addr_of(ring); n = w(p8(n), 0)) {
            if ((u32(w(p8(n), 8)) & 0xe0000000u) == 0x40000000u) {
                hd = w(p8(n), 8);
                break;
            }
        }
    }
    handle_release2(addr_of(g_00577518.get()), hd);
    w(in, 0xec) = u32(w(in, 0xec)) & ~0x100000u;
    r[0x2c] = 1;
    u8* t = p8(w(r, 0x18));
    if (t[0x16] == 0 && r[0x2d] == 0) saved_broken_add2(p8(w(r, 0x1c)));
    be<u32> q[9] = {};
    q[5] = w(r, 0x1c);
    coll_obj_set_query2(q);
    u8* piece = p8(w(r, 0x20));
    if (u16(at<be<u16>>(piece, 4)) & 4) class_slot(piece, 0x20);
    if (p8(w(r, 0x18))[0x16] == 3) {
        auto* o = ptr<engine::Instance>(u32(w(r, 0x1c)));
        auto* parent = ptr<engine::Instance>(u32(w(o, 0xb0)));
        if (u32(w(parent, 0xb0))) {
            engine::Mat4 m;
            if (s16(o->joint) == engine::kJointNone) {
                m = o->local;
            } else {
                if (u64(o->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(o, engine::g_xform_stamp);
                m = o->world;
            }
            engine::instance_detach2(parent, o, 0);
            o->local = m;
            engine::node_touch(o);
        }
    }
    script_instance_end2(ptr<engine::Instance>(u32(w(r, 0x1c))));
    u8* anim = child_of(p8(w(r, 0x1c)), 3);
    if (anim) {
        engine::anim_player_seek2(anim, 0.0f);
        f(anim, 0x2c) = 1.0f;
        if (!(u16(at<be<u16>>(anim, 4)) & 4)) class_slot(anim, 0x18);
    }
    post_word(p8(w(r, 0x1c)), 0x3fa, 0);
    if (!(p8(w(r, 0x18))[0x17] & 1) || !anim) return;
    if (u8* pool = p8(u32(g_00576c68)); pool && !u32(w(pool, 4))) return;
    u8* o = p8(w(r, 0x1c));
    u8* ps = break_piece_alloc2();
    break_pieces_init2(ps, o);
    w(r, 0x14) = addr_of(ps);
}

// @gow2 00055930  (GOW1 break_pieces_update 0x50598) the pieces' frame. The reach is measured from the root joint,
// or (GOW2) from the first bounding sphere's centre carried by the model part's joint (class 15, its +0xe8 record's
// +0x14) when there is one; the ground test still uses the root's height. One on its animation follows its joint
// (its speed from the move over the scaled frame step) until a segment from 1.6 above it down to 16 below the joint
// finds ground more than 1.6 off the root's height (or none where the root is that far above): then it falls. A
// falling one gets gravity (-640), moves, and bounces off what the segment from 1.6 above to 1.6 below its new
// place hits (a quarter of its speed, reflected about the hit normal); its joint's local matrix (+0x20) is its new
// world place under its parent's world matrix. The bounding spheres then reach the farthest piece (+32), and the
// model's world joints are made again.
void break_pieces_update2(u8* ps, u8* in) {
    using engine::Mat4;
    using engine::Vec4;
    auto F = [](u8* b, u32 o) -> be<f32>& { return *reinterpret_cast<be<f32>*>(b + o); };
    u8* mb = p8(w(in, 0xfc));
    auto* m = reinterpret_cast<engine::Model*>(mb);
    auto upd = [&] { if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp); };
    auto world = [&](u32 j) { return reinterpret_cast<Mat4*>(p8(w(mb, 0x54) + j * 0x40)); };
    u8* joints = p8(w(mb, 0x5c));
    upd();
    const Mat4 root = *world(u16(*reinterpret_cast<be<u16>*>(mb + 0x8a)));
    const f32 ry = root.m[13];
    f32 cx = root.m[12], cy = ry, cz = root.m[14];
    const u32 plink = w(in, 0xb8 + u32(g_007eec74[15]) * 4);
    if (plink && plink != 0x14) {
        u8* part = p8(plink - 0x14);
        const u32 jj = u16(*reinterpret_cast<be<u16>*>(p8(w(p8(w(part, 0xe8)), 0)) + 0x14));
        be<f32> sp[4];
        instance_bound_sphere2(sp, in);
        const f32 x = sp[0], y = sp[1], z = sp[2];
        upd();
        const Mat4& jm = *world(jj);
        cz = z * f32(jm.m[10]) + (x * f32(jm.m[2]) + y * f32(jm.m[6])) + f32(jm.m[14]);
        cx = z * f32(jm.m[8]) + (x * f32(jm.m[0]) + y * f32(jm.m[4])) + f32(jm.m[12]);
        cy = z * f32(jm.m[9]) + (x * f32(jm.m[1]) + y * f32(jm.m[5])) + f32(jm.m[13]);
    }
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q.mask = 0x4b330000u;
    q.report = nullptr;
    q.flags = 2;
    q._10[0] = 0;
    q._10[1] = addr_of(in);
    q._10[2] = 0;
    q.data = 0;
    q._20 = 0;
    const s32 n = s32(w(ps, 0xc00));
    f32 reach = 0.0f;
    s32 inv_of = -1;
    Mat4 inv{};   // (the PS3 leaves it unset until the first falling piece fills it)
    const u32 level = u32(g_006b9ce8);
    for (s32 i = 0; i < n; ++i) {
        u8* p = ps + i * 0x30;
        const u32 j = w(p, 0x24);
        upd();
        Mat4 wm = *world(j);
        f32 px, py, pz, pw, vx, vy, vz, vw;
        if (w(p, 0x2c) & 1) {
            const f32 dt = f32(g_0056bafc[0]) * f32(g_0056baf0);
            const f32 wx = wm.m[12], wy = wm.m[13], wz = wm.m[14], ww = wm.m[15];
            const Vec4 from{f32(F(p, 0)) + 0.0f, f32(F(p, 4)) + 1.6f, f32(F(p, 8)) + 0.0f, f32(F(p, 0xc)) + 0.0f};
            const Vec4 to{wx, wy - 16.0f, wz, ww};
            vx = (wx - f32(F(p, 0))) / dt;
            vy = (wy - f32(F(p, 4))) / dt;
            vz = (wz - f32(F(p, 8))) / dt;
            vw = (ww - f32(F(p, 0xc))) / dt;
            bool off;
            if (level_hit_segment2(level, from, to)) off = std::fabs(f32(coll_hit2().point.y) - ry) > 1.6f;
            else off = ry - 1.6f > wy - 16.0f;
            px = wx;
            py = wy;
            pz = wz;
            pw = ww;
            if (off) w(p, 0x2c) = w(p, 0x2c) & ~1u;
        }
        if (!(w(p, 0x2c) & 1)) {
            const s32 parent = s16(*reinterpret_cast<be<u16>*>(joints + j * 16 + 8));
            if (parent != inv_of) {
                upd();
                render::mat4_inverse_affine(&inv, world(u32(parent)));
            }
            const f32 dt = f32(g_0056bafc[0]) * f32(g_0056baf0);
            const f32 ox = F(p, 0), oy = F(p, 4), oz = F(p, 8), ow = F(p, 0xc);
            const f32 ux = F(p, 0x10), uy = F(p, 0x14), uz = F(p, 0x18), uw = F(p, 0x1c);
            vy = dt * -640.0f + uy;
            const Vec4 from{ox + 0.0f, oy + 1.6f, oz + 0.0f, ow + 0.0f};
            px = dt * ux + ox;
            py = dt * vy + oy;
            pz = dt * uz + oz;
            const Vec4 to{px, py - 1.6f, pz, dt * uw + ow};
            vx = ux;
            vz = uz;
            vw = uw;
            if (level_hit_segment2(level, from, to)) {
                f32 sx = ux * 0.25f, sy = uy * 0.25f, sz = uz * 0.25f;
                const Vec4& nn = coll_hit2().normal;
                const f32 nx = nn.x, ny = nn.y, nz = nn.z, nw = nn.w;
                f32 d = sx * nx + sy * ny + sz * nz;
                d = d + d;
                sx = sx - d * nx;
                sy = sy - d * ny;
                sz = sz - d * nz;
                vw = uw * 0.25f - d * nw;
                px = sx * dt + ox;
                py = sy * dt + oy;
                pz = sz * dt + oz;
                vx = sx;
                vy = sy;
                vz = sz;
            }
            wm.m[12] = px;
            wm.m[13] = py;
            wm.m[14] = pz;
            wm.m[15] = 1.0f;
            Mat4 local;
            render::mat4_mul(&local, &wm, &inv);
            *reinterpret_cast<Mat4*>(p8(w(p, 0x20))) = local;
            inv_of = parent;
            pw = 1.0f;
        }
        const f32 dx = px - cx, dy = py - cy, dz = pz - cz;
        const f32 dist = std::sqrt(dz * dz + (dx * dx + dy * dy));
        if (dist > reach) reach = dist;
        F(p, 0x10) = vx;
        F(p, 0x14) = vy;
        F(p, 0x18) = vz;
        F(p, 0x1c) = vw;
        F(p, 0) = px;
        F(p, 4) = py;
        F(p, 8) = pz;
        F(p, 0xc) = pw;
    }
    instance_bound_radius_set2(in, n > 0 ? reach + 32.0f : 32.0f);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    m->stamp = 0;
}

namespace {
// a half float of the Brkb entry (sign and 15 bits below it, over 2^-112)
f32 half_at(u8* t, u32 off) {
    const u32 h = *reinterpret_cast<be<u16>*>(t + off);
    return std::bit_cast<f32>(((h & 0x8000u) << 16) | ((h & 0x7fffu) << 13)) / std::bit_cast<f32>(0x07800000u);
}
}  // namespace

// @gow2 00053ed4  (GOW1 break_fade 0x4e8f4) the broken instance's fade: under 0.01 its effects (classes 0xf, 0x19,
// 0x20, 0x17, 0x15) are switched off; otherwise its model part (class 15) takes the alpha and, when the part is
// inactive (+4 bit 2 clear), they are switched on (no part: nothing)
void break_fade2(u8* in, f32 alpha) {
    static const u32 k_cls[5] = {0xf, 0x19, 0x20, 0x17, 0x15};
    auto* ins = reinterpret_cast<engine::Instance*>(in);
    if (alpha < 0.01f) {
        for (u32 c : k_cls) instance_children_switch2(ins, 2, c, 0);
        return;
    }
    u8* part = child_of(in, 15);
    if (!part) return;
    c13_part_set_alpha2(reinterpret_cast<engine::C13Part*>(part), alpha);
    if (u32(*reinterpret_cast<be<u16>*>(part + 4)) & 4) return;
    for (u32 c : k_cls) instance_children_switch2(ins, 1, c, 0);
}

// @gow2 00056258  (GOW1 break_record_frame) the broken record's frame: its time (+0x24) on by the frame step, its
// pieces (+0x14) moved, and between the Brkb entry's (+0x18) fade start (+0x12) and its end (+ length +0x14) the
// instance (+0x1c) fades out (1 - the part of the length gone; a zero length: at once). 1 once past the end
u32 break_record_frame2(u8* r) {
    auto& t = *reinterpret_cast<be<f32>*>(r + 0x24);
    t = f32(g_0056bafc[0]) * f32(g_0056baf0) + f32(t);
    if (u32 pieces = w(r, 0x14)) break_pieces_update2(p8(pieces), p8(w(r, 0x1c)));
    u8* tm = p8(w(r, 0x18));
    const f32 start = half_at(tm, 0x12);
    if (start <= f32(t) && half_at(tm, 0x14) + half_at(tm, 0x12) >= f32(t)) {
        const f32 len = half_at(tm, 0x14);
        const f32 a = len > 0.0f ? 1.0f - (f32(t) - half_at(tm, 0x12)) / len : 0.0f;
        break_fade2(p8(w(r, 0x1c)), a);
    }
    return f32(t) > half_at(tm, 0x14) + half_at(tm, 0x12) ? 1u : 0u;
}

}  // namespace gowc::game
namespace gowc::engine {

// @gow2 003a87e8  GOW1 breakable_intact_handle 0x362ad8: 0x3f1 (its health gone; whoever its +0x30 handle names
// hears 0x405) and 0x40c break it (fourth state); hits (0x3fc, 0x40f: damage, heavy) take health; 0x3f7 finishes
HfsmState* breakable_intact_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* r = hfsm_behaviour(h) + 4;
    switch (msg_id(msg)) {
    case 0x3f1: {
        leave2(self, h, msg);
        const u32 hd = at<be<u32>>(r, 0x30);
        u8* e = ptr<u8>(u32(addr_of(g_00577518.get())) + 8 + (hd & 0x1ff) * 12);
        if (u32(at<be<u32>>(e, 0)) == hd) {
            if (const u32 to = at<be<u32>>(e, 4)) {
                InstanceEvent m{};
                m.type = 0x405;
                message_post2(obj_class_by_index(19), ptr<void>(to), &m);
            }
        }
        game::break_record_shatter2(r);
        return sibling2(self, 0x1c);
    }
    case 0x40c:
        leave2(self, h, msg);
        game::break_record_shatter2(r);
        return sibling2(self, 0x1c);
    case 0x3fc:
    case 0x40f:
        game::break_record_hit2(r, f32(s64(u64(u32(at<be<u32>>(msg, 4))))), s32(u32(at<be<u32>>(msg, 8))));   // (the word as unsigned)
        return nullptr;
    case 0x3f7:
        leave2(self, h, msg);
        game::break_record_finish2(r);
        return sibling2(self, 0x24);
    default:
        return to_parent2(self, h, msg);
    }
}

// @gow2 003a848c  GOW1 breakable_broken_handle 0x36277c: each frame the record's frame (0x56258); when its window is
// over, or on 0x3f7, it finishes (fifth state)
HfsmState* breakable_broken_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    u8* r = hfsm_behaviour(h) + 4;
    const u16 id = msg_id(msg);
    if (id == 0x3f7 || (id == 0x64 && u8(game::break_record_frame2(r)) != 0)) {
        leave2(self, h, msg);
        game::break_record_finish2(r);
        return sibling2(self, 0x24);
    }
    return to_parent2(self, h, msg);
}

// @gow2 003a8abc  GOW1 breakable_done_handle 0x362f90: 0x7c or 0x3f7 start it again from the behaviour's data
// (second state)
HfsmState* breakable_done_handle2(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    const u16 id = msg_id(msg);
    if (id != 0x7c && id != 0x3f7) return to_parent2(self, h, msg);
    leave2(self, h, msg);
    const u32 hash = *reinterpret_cast<be<u32>*>(push_pull_data(h));
    game::break_record_start2(hfsm_behaviour(h) + 4, h, hash);
    return sibling2(self, 0xc);
}

// @gow2 000f7ed0  GOW1 breakable_enter 0xdf1a8: the first child state
HfsmState* breakable_enter2(Behaviour* b, Hfsm*, HfsmMsg*) { return &static_cast<Breakable2*>(b)->states[0]; }

void breakable_destruct2(Behaviour* b);
void breakable_destroy2(Behaviour* b);

namespace {
using HandleFn = HfsmState* (*)(HfsmState*, Hfsm*, HfsmMsg*);
#define HF(a) reinterpret_cast<HandleFn>(a)
const BehaviourVt k_breakable_vt2 = {breakable_destruct2, breakable_destroy2, breakable_enter2};   // 0x512378
const HfsmStateVt k_breakable_root_vt2 = {breakable_root_handle2, foe::enemy1_exit_none};    // 0x5123b0
const HfsmStateVt k_breakable_state_vt2[5] = {
    {breakable_wait_handle2, foe::enemy1_child_exit},   // 0x5123c0
    {breakable_ready_handle2, foe::enemy1_child_exit},    // 0x5123d0
    {breakable_intact_handle2, foe::enemy1_child_exit},   // 0x5123e0
    {breakable_broken_handle2, foe::enemy1_child_exit},   // 0x5123f0
    {breakable_done_handle2, foe::enemy1_child_exit},     // 0x512400
};
#undef HF
}  // namespace

// @gow2 000f7fa0  a Breakable back to the "hfsmBreakable" pool of its heap
void breakable_free2(Behaviour* b) {
    if (mem::Pool* pool = dyna_pool_find(g_0058cc18 + 4, mem::heap_of(addr_of(b)))) mem::pool_free(pool, b);
}

// @gow2 003a8420  GOW1 breakable_destruct 0x362d54: the record let go, then the base's table
void breakable_destruct2(Behaviour* b) {
    b->vt = &k_breakable_vt2;
    game::break_record_release2(reinterpret_cast<u8*>(b) + 4);
    b->vt = &k_behaviour_base_vt2;
}

// @gow2 003a8a64  GOW1 breakable_destroy 0x362dcc: ... and freed
void breakable_destroy2(Behaviour* b) {
    breakable_destruct2(b);
    breakable_free2(b);
}

// @gow2 000f8004  a Breakable from the "hfsmBreakable" pool of the level's heap (null when it has none)
Behaviour* breakable_alloc2(u8* level) {
    mem::Pool* pool = dyna_pool_find(g_0058cc18 + 4, ptr<mem::Heap>(u32(at<be<u32>>(level, 0x9c))));
    return pool ? static_cast<Behaviour*>(mem::pool_alloc(pool)) : nullptr;
}

// @gow2 000f8054  GOW1 breakable_create 0xdf290: Breakable's behaviour-type create slot
void* breakable_create2(behavior::BehaviorType*) {
    ObjClass* wc = obj_class_by_index(0x16);
    auto* o = static_cast<Breakable2*>(breakable_alloc2(ptr<u8>(wc->vt->slot_48(wc))));
    o->vt = &k_breakable_vt2;
    game::break_record_init2(o->rec);
    o->root.vt = &k_breakable_root_vt2;
    for (int i = 0; i < 5; ++i) {
        o->states[i].parent = &o->root;
        o->states[i].vt = &k_breakable_state_vt2[i];
    }
    return o;
}

}  // namespace gowc::engine

namespace gowc::game {
u32 saved_broken_vt_addr2() { return addr_of(k_saved_broken_vt2); }   // (its table, for records_save2.cpp's record read)
}  // namespace gowc::game
