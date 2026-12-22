// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Shield and its shields (0x1359f4-0x13d190; the list / pool and what a level going does are in shield2.cpp, the unit's statics in unit_inits.cpp). GOW1 has
// no such script.
//
// A shield (0x12ac bytes from the "SC_Shield" pool of its level's heap, vtable 0x512c70) is a hit listener (+0x1c8)
// of a creature, the holder (+0x1220): up to 32 pieces (+0x10, 0x90 each, vtable 0x512c98), each an instance
// (+0x70) that circles the holder (list +0x1270) or flies out to a point / creature and back (list +0x1274). A
// class-4 handle (+0x129c, callback shield_handle_frame2) runs the shield every frame. SCR_Shield's first run with
// command 0 makes one for the creature of its handle (+0x64); later runs give commands (the record's +0x14 byte) to
// the shield a creature listens to. Every run ends the script at once.
//
// The shield (offsets): +0 vtable  +4 flags (1 off, 2 thrown, 4 thrown and holding, 8 / 0x10 show the pieces of the
//   two lists, 0x10 also: keep running without a holder)  +8 the hit points  +0xc the move it takes hits from (-1:
//   any)  +0x10 the pieces  +0x1210 the holder's target (below)  +0x1238 a second target  +0x1260 the pieces in use
//   +0x1264 the most  +0x1268 the high-water index  +0x126c a piece timer  +0x1270 the circling list  +0x1274 the
//   flying list  +0x1278 the definition  +0x127c a sub-listener (0x14: vtable 0x512cb0, +4 flags, +8, +0xc, +0x10
//   the shield)  +0x1290 a float  +0x1294 the move (copied to +0xc)  +0x1298 the level  +0x129c the class-4 handle
//   +0x12a0 the current target  +0x12a4 the throw radius  +0x12a8 the pieces to send back
// A target (0x28): +0 the point  +0x10 a handle  +0x14 its joint (-1: the creature's own point)  +0x18 the radius
//   (at least 1.6)  +0x1c a speed  +0x20 / +0x24 a random speed's centre and spread
// A piece: +0 vtable  +4 flags (1 circling, 2 scattered, 4 thrown, 8 pulled, 0x200 holder dead, 0x400 hidden,
//   0x800 solid, 0x1000 turns the other way, 0x2000 to be dropped, 0x4000 thrown, 0x8000 free)  +8 hit points
//   +0xc the move  +0x10 the last target point  +0x20 its direction  +0x30 its velocity  +0x40 the target point
//   +0x50 the target's handle  +0x54 its joint  +0x58 the radius  +0x5c / +0x60 speeds  +0x68 the next piece
//   +0x6c the shield  +0x70 the instance  +0x74 the damping  +0x78 the angle  +0x7c the reach  +0x80 a timer
// The definition (the creature's data +0xc, self-relative): +0 flags  +4 / +8 / +0xc (hit points) floats  +0x10
//   the move  +0x14 the kind of creature looked for  +0x18..+0x2c effect / sound hashes  +0x30 s8 the pieces
//   +0x32 s8  +0x34..+0x40 radii  +0x44 u8 flags  +0x48 the piece instance  +0x4c / +0x50 the hide / show effects
//   +0x54 / +0x58 the pieces' move  +0x5c..+0x8c floats
#include <bit>
#include <cmath>
#include <initializer_list>

#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/c4_handle2.h"
#include "gow2/game/effect_handle2.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;    // the object handle table (12-byte entries from +8: handle, node, actor)
extern gowc::be<gowc::u32> g_00577968;    // the player (+4 the hero)
extern gowc::u8 g_0058dd34[0xa4];         // SC_Shield (+0 list, +8 descriptor, +0x1c / +0x20 / +0x24 the search)
extern gowc::be<gowc::u32> g_006b9ce8;    // the default level
extern gowc::u8 g_0056bc90[0x30];         // a constants block (+0x28 the far distance)
extern gowc::be<gowc::u32> g_007eec74[];  // the instances' child-list slots by class
extern gowc::be<gowc::f32> g_0056bafc[];  // the time-scale groups' rates
extern gowc::be<gowc::f32> g_0056baf0;    // the frame step (60ths)
}

namespace gowc::engine {
ObjClass* c4_obj_parent_level(ObjHdr* o);   // 0x24eed8 (instance_level.cpp)
Instance* instance_from_hash2(u32 hash);    // 0x24edd8 (instance2.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
mem::Pool* dyna_pool_find(u8* desc, mem::Heap* heap);   // 0x2abbb8 (dyna_pool.cpp)
}  // namespace gowc::engine

namespace gowc::game {
struct GhostTrail;
void ghost_trail_frame2(GhostTrail* g);                  // 0x10dc1c (ghost_trail2.cpp)
void creature_play_hashed2(u8* c, u32 hash);             // 0x624c0 (rage_titans2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);       // 0x256c6c (creature2.cpp)
void move_events2(u8* m);                                // 0xea0ec (move_events2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);                             // 0xeeeac (combat_contact2.cpp)
void shield_piece_unhook2(u8* x);                        // 0x135c3c (shield2.cpp)
void shield_piece_release2(u8* x);                       // 0x135e0c (shield2.cpp)
void shield_empty2(u8* s);                               // 0x13601c (shield2.cpp)
u32 slot_ret0_c6(void*);                                 // 0x3b6860 / 0x3b6868 / 0x3b6870 (vslots_c6.cpp)
s32 slot_ret1_c6(void*);                                 // 0x3b6884 / 0x3b688c (vslots_c6.cpp)
u32 flag_4_bit0_c6(const u8* o);                         // 0x3b6878 (vslots_c6.cpp)
void hide_129c_c7(u8* o);                                // 0x135d34 (vslots_c7.cpp)

namespace {
using engine::Mat4;
using engine::Vec4;

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u16 h16(void* base, u32 off) { return at<be<u16>>(base, off); }
s32 sb(void* base, u32 off) { return s8(static_cast<u8*>(base)[off]); }
u8* p8(u32 a) { return ptr<u8>(a); }

u8* S() { return g_0058dd34; }
u8* def_of(u8* s) { return p8(w(s, 0x1278)); }
u8* tgt_of(u8* s) { return p8(w(s, 0x12a0)); }
u8* shield_of(u8* x) { return p8(w(x, 0x6c)); }
f32 dfv(u8* s, u32 off) { return f(def_of(s), off); }   // a definition float
u8* piece_at(u8* s, u32 i) { return s + 0x10 + i * 0x90; }

// the handle table's entry for h (its slot only: the caller compares the handle)
u8* slot_of(u32 h) { return p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12); }
// the actor of a plain handle (top bits clear, still live); null otherwise
u8* handle_actor(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = slot_of(h);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}
// the first plain handle on an instance's ring (+0xf4: nodes {next, prev, handle}); 0: none
u32 ring_first_plain(u8* inst) {
    const u32 head = w(inst, 0xf4);
    if (!head) return 0;
    for (u32 n = w(p8(head), 0); n != head; n = w(p8(n), 0)) {
        const u32 h = w(p8(n), 8);
        if (!(h & 0xe0000000u)) return h;
    }
    return 0;
}
// a node's matrix: its local one without a joint (+0x60 -1), else its world one (+0x70), brought up to date
const be<f32>* node_m(u8* n) {
    if (s16(at<be<s16>>(n, 0x60)) == -1) return &f(n, 0x20);
    if (u64(at<be<u64>>(n, 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
    return &f(n, 0x70);
}
// the transform stamp moved on and given to the instance (0 when it has a joint: its world matrix is then stale)
void stamp_instance(u8* in) {
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    at<be<u64>>(in, 0x68) = s16(at<be<s16>>(in, 0x60)) == -1 ? u64(engine::g_xform_stamp) : 0u;
}
engine::ObjClass* class_of(u8* o) { return engine::obj_class_of(reinterpret_cast<engine::ObjHdr*>(o)); }
void obj_activate(u8* o) {
    engine::ObjClass* c = class_of(o);
    c->vt->activate(c, reinterpret_cast<engine::ObjHdr*>(o));
}
void obj_deactivate(u8* o) {
    engine::ObjClass* c = class_of(o);
    c->vt->deactivate(c, reinterpret_cast<engine::ObjHdr*>(o));
}

// the current level made `level` (class 22 slot 0x40 on its header) unless it already is; true: pushed
bool level_push(u8* level) {
    engine::ObjClass* c22 = engine::class_by_type(22);
    if (c22->vt->slot_48(c22) == addr_of(level)) return false;
    auto* hdr = reinterpret_cast<engine::ObjHdr*>(level + 4);
    engine::ObjClass* c = engine::obj_class_of(hdr);
    c->vt->slot_40(c, hdr);
    return true;
}
void level_pop() {
    engine::ObjClass* c22 = engine::class_by_type(22);
    c22->vt->slot_44(c22);
}
// the level an instance lives in (class 1 slot 0x50, its +0x88)
u8* level_of_instance(u8* in) {
    engine::ObjClass* c1 = engine::class_by_type(1);
    return p8(w(static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<engine::ObjHdr*>(in))), 0x88));
}

f32 half(u16 h) {
    return std::bit_cast<f32>(((h & 0x8000u) << 16) | ((h & 0x7fffu) << 13)) / std::bit_cast<f32>(0x07800000u);
}
// a random value of the spread around the centre
f32 rand_range(f32 centre, f32 spread) {
    const f32 lo = std::fmaf(spread, -0.5f, centre);
    const f32 hi = std::fmaf(spread, 0.5f, centre);
    return std::fmaf(engine::rng_next(&engine::g_rng), hi - lo, lo);
}
Vec4 vec_at(u8* p, u32 off) { return Vec4{f(p, off), f(p, off + 4), f(p, off + 8), f(p, off + 12)}; }
void set_vec(u8* p, u32 off, const Vec4& v) {
    f(p, off) = f32(v.x);
    f(p, off + 4) = f32(v.y);
    f(p, off + 8) = f32(v.z);
    f(p, off + 12) = f32(v.w);
}
void set_vec(u8* p, u32 off, f32 x, f32 y, f32 z, f32 ww) {
    f(p, off) = x;
    f(p, off + 4) = y;
    f(p, off + 8) = z;
    f(p, off + 12) = ww;
}
// the instances' child list of class 4: its first object's ghost trail (+0x50), if any
GhostTrail* ghost_trail_of(u8* in) {
    const u32 c = w(in, 0xb8 + u32(g_007eec74[4]) * 4);
    if (!c || c == 0x14) return nullptr;
    return ptr<GhostTrail>(u32(w(p8(c - 0x14), 0x50)));
}

// the segment query of the default level from `from` to `to` (category 0x80000000, mask 0x4d330042, nearest)
bool ground_hit(Vec4 from, Vec4 to) {
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q._20 = 0u;
    q.mask = 0x4d330042u;
    q.flags = 2u;
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[1] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    return level_hit_segment2(u32(g_006b9ce8), from, to) != 0;
}

struct ShieldVt2 {
    s32 (*is_shield)(void*);                                         // 0x00
    u32 (*is_piece)(void*);                                          // 0x04
    u32 (*off)(void*);                                               // 0x08
    f32 (*take_hit)(u8*, f32, u32, s32, Vec4, be<f32>*);             // 0x0c
    void (*dtor)(u8*);                                               // 0x10
    void (*destroy)(u8*);                                            // 0x14
    void (*hide)(u8*);                                               // 0x18
};
struct PieceVt2 {
    u32 (*is_shield)(void*);                                         // 0x00
    s32 (*is_piece)(void*);                                          // 0x04
    u32 (*off)(void*);                                               // 0x08
    f32 (*take_hit)(u8*, f32, u32, s32, Vec4, be<f32>*);             // 0x0c
};
struct ListenerVt2 {
    u32 (*is_shield)(void*);                                         // 0x00
    u32 (*is_piece)(void*);                                          // 0x04
    u32 (*off)(const u8*);                                           // 0x08
    f32 (*take_hit)(u8*, f32, u32, s32, Vec4, be<f32>*);             // 0x0c
};
}  // namespace

f32 shield_base_take_hit2(u8* x, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out);
f32 shield_take_hit2(u8* s, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out);
f32 shield_piece_take_hit2(u8* x, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out);
f32 shield_listener_take_hit2(u8* l, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out);
void shield_dtor2(u8* s);
void shield_destroy2(u8* s);
s32 shield_touch_report2();
void shield_handle_frame2(engine::C4Obj* h);
void shield_handle_release2(u8* h);

namespace {
const ShieldVt2 kShieldVt2 = {   // @gow2 00512c70
    slot_ret1_c6, slot_ret0_c6, slot_ret0_c6, shield_take_hit2, shield_dtor2, shield_destroy2, hide_129c_c7,
};
const PieceVt2 kPieceVt2 = {   // @gow2 00512c98
    slot_ret0_c6, slot_ret1_c6, slot_ret0_c6, shield_piece_take_hit2,
};
const ListenerVt2 kListenerVt2 = {   // @gow2 00512cb0
    slot_ret0_c6, slot_ret0_c6, flag_4_bit0_c6, shield_listener_take_hit2,
};
}  // namespace

// ---- hits

// @gow2 001359f4  (table 0x512cc8, the base of the shield, its pieces and its sub-listener) a hit: unless slot 2 says
// "off", the move it takes (+0xc; -1 any) eats into the hit points (+8) while they last. Returns the damage left over
// (all of it once the points are gone, none for another move); `out` gets what was taken.
f32 shield_base_take_hit2(u8* x, f32 dmg, u32, s32 move, Vec4, be<f32>* out) {
    f32 left = 0.0f;
    if (engine::vcall<u32>(x, 2) == 0) {
        const s32 m = s32(w(x, 0xc));
        if (m == -1 || m == move) {
            const f32 hp = f(x, 8);
            if (hp > 0.0f) {
                const f32 rest = hp - dmg;
                f(x, 8) = rest;
                if (rest <= 0.0f) left = -rest;
            } else {
                left = dmg;
            }
        }
    }
    if (out) {
        f32 took = dmg - left;
        if (took < 0.0f) took = 0.0f;
        *out = took;
    }
    return left;
}

// @gow2 00135aec  (table 0x512cb0) the sub-listener's hit: none while it is off (all taken), else the shield's
f32 shield_listener_take_hit2(u8* l, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out) {
    if (engine::vcall<u32>(l, 2) != 0) {
        if (out) *out = dmg;
        return 0.0f;
    }
    return engine::vcall<f32>(p8(w(l, 0x10)), 3, dmg, r4, move, pos, out);
}

// @gow2 00135ca0  a piece's hit points and move from the definition (+0x5c, +0x54)
void shield_piece_points2(u8* x) {
    u8* d = def_of(shield_of(x));
    w(x, 0xc) = u32(w(d, 0x54));
    f(x, 8) = f32(f(d, 0x5c));
}

// @gow2 00135cc0  the sub-listener put on the creature (+0x1c8) with definition flag 0x4000 (off with flag 0x8000)
// unless it has one; without flag 0x4000 the creature's listener is cleared
void shield_listen2(u8* s, u8*, u8* c) {
    if (!c) return;
    const u16 d = h16(def_of(s), 0);
    if (!(d & 0x4000)) {
        w(c, 0x1c8) = 0u;
        return;
    }
    if (w(c, 0x1c8)) return;
    u8* l = s + 0x127c;
    w(l, 4) = (d & 0x8000) ? (u32(w(l, 4)) | 1u) : (u32(w(l, 4)) & ~1u);
    w(s, 0x128c) = addr_of(s);
    w(c, 0x1c8) = addr_of(l);
}

// @gow2 00135d48  a free piece (+4 0x8000 up to the high-water mark; else the next) put at the head of `list`;
// 0 when the shield has its most
s32 shield_piece_take2(u8* s, be<u32>* list) {
    if (u32(w(s, 0x1260)) >= u32(w(s, 0x1264))) return 0;
    const u32 hw = w(s, 0x1268);
    u32 i = 0;
    while (i < hw && !(u32(w(piece_at(s, i), 4)) & 0x8000)) ++i;
    u8* x = piece_at(s, i);
    w(x, 0x68) = u32(*list);
    *list = addr_of(x);
    const u32 used = u32(w(s, 0x1260)) + 1;
    w(s, 0x1260) = used;
    if (used >= hw) w(s, 0x1268) = used;
    return 1;
}

namespace {
// x taken off the list at `list` (linked through +0x68); false: not on it
bool unlink(be<u32>* list, u8* x) {
    if (!*list) return false;
    if (u32(*list) == addr_of(x)) {
        *list = u32(w(x, 0x68));
        return true;
    }
    for (u32 k = *list; k; k = w(p8(k), 0x68)) {
        if (u32(w(p8(k), 0x68)) == addr_of(x)) {
            w(p8(k), 0x68) = u32(w(x, 0x68));
            return true;
        }
    }
    return false;
}
}  // namespace

// @gow2 00135f20  a piece taken off its list (the flying one first) and let go; the high-water mark back to 0 with
// the last one. 0: not the shield's.
s32 shield_piece_drop2(u8* s, u8* x) {
    if (!x) return 0;
    if (!unlink(&w(s, 0x1274), x) && !unlink(&w(s, 0x1270), x)) return 0;
    shield_piece_release2(x);
    const u32 used = u32(w(s, 0x1260)) - 1;
    w(s, 0x1260) = used;
    if (used == 0) w(s, 0x1268) = 0u;
    return 1;
}

// @gow2 001362a8  an object given back to the shield pool of the level's heap (+0x9c)
void shield_free_in2(u8* o, u8* level) {
    if (mem::Pool* p = engine::dyna_pool_find(S() + 8, ptr<mem::Heap>(u32(w(level, 0x9c))))) mem::pool_free(p, o);
}

// @gow2 00136300  a shield from the pool of the level's heap (+0x9c); null without the pool
u8* shield_alloc2(u8* level) {
    mem::Pool* p = engine::dyna_pool_find(S() + 8, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return p ? static_cast<u8*>(mem::pool_alloc(p)) : nullptr;
}

// @gow2 00136350  a shield given back to the pool of the heap it lies in
void shield_free2(u8* s) {
    if (mem::Pool* p = engine::dyna_pool_find(S() + 8, mem::heap_of(addr_of(s)))) mem::pool_free(p, s);
}

// @gow2 001363b4  a creature's listener (+0x1c8) forgotten when its slot 0 says 0
void creature_listener_check2(u8* c) {
    if (const u32 l = w(c, 0x1c8)) {
        if (engine::vcall<u32>(p8(l), 0) == 0) w(c, 0x1c8) = 0u;
    }
}

// @gow2 0013641c  (table 0x512c98) a piece's hit: all of it passes unless the piece is solid (+4 0x800); its points
// gone: with definition byte +0x44 bits 0..1 it is marked (0x200: the holder dies with the hit, or without bit 0)
// and times out (+0x80 = def +0x60); else with bit 3 it is dropped
f32 shield_piece_take_hit2(u8* x, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out) {
    if (!(u32(w(x, 4)) & 0x800)) {
        if (out) *out = 0.0f;
        return dmg;
    }
    const f32 left = shield_base_take_hit2(x, dmg, r4, move, pos, out);
    if (!(f32(f(x, 8)) <= 0.0f)) return left;
    u8* holder = handle_actor(w(x, 0x50));
    u8* s = shield_of(x);
    const u8 b = def_of(s)[0x44];
    if (b & 3) {
        u32 dead = 0x200;
        if (holder && (b & 1)) dead = (f32(f(holder, 0x170)) - left <= 0.0f) ? 0x200u : 0u;
        w(x, 4) = (u32(w(x, 4)) & ~0x200u) | dead;
        f(x, 0x80) = dfv(s, 0x60);
    } else if (b & 8) {
        shield_piece_drop2(s, x);
    }
    return left;
}

// ---- the handle

// @gow2 00136600  (the class-4 handle's release) the shield emptied (unless its level is going: flag 2) and
// destroyed (slot 5)
void shield_handle_release2(u8* h) {
    u8* s = p8(w(h, 0x50));
    u8* lvl = reinterpret_cast<u8*>(engine::c4_obj_parent_level(reinterpret_cast<engine::ObjHdr*>(h)));
    if (!(h16(lvl, 8) & 2)) shield_empty2(s);
    if (s) engine::vcall<void>(s, 5);
    w(h, 0x50) = 0u;
}

// ---- looking for a creature

// @gow2 00136690  (a level touch report) a touched object's instance (the shape's +0x18) listed in the search
// (0x58dd34 +0x24, at most 32) when its first creature has no listener, lives, is not busy (its moves' 0x600000,
// brought up to this frame) and, with a kind wanted (+0x20, not -1), is of that kind (its data +8 +0xc). 11: skip.
s32 shield_touch_report2() {
    u8* st = S();
    if (u32(w(st, 0x1c)) > 0x1f) return 11;
    const u32 shape = coll_hit2().shape;
    u8* inst = shape ? p8(w(p8(shape), 0x18)) : nullptr;
    u8* c = handle_actor(ring_first_plain(inst));
    if (!c || w(c, 0x1c8) || !(f32(f(c, 0x170)) > 0.0f)) return 11;
    if (u8* hv = p8(w(c, 0x1c0))) {
        const u32 ring = addr_of(hv) + 0xa8;
        if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
            for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
                u8* m = p8(w(p8(n), 8));
                if (u32(w(m, 0x50)) != u32(::gowc::render::g_video.frame)) {
                    w(m, 0x50) = u32(::gowc::render::g_video.frame);
                    move_events2(m);
                }
            }
        }
        u32 busy = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x600000u;
        for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) busy |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & 0x600000u;
        if (busy) return 11;
    }
    const s32 want = s32(w(st, 0x20));
    if (want != -1) {
        u8* d = p8(w(c, 8)) + 8;
        u8* rec = w(d, 0) ? d + u32(w(d, 0)) : nullptr;
        if (sb(rec, 0xc) != want) return 11;
    }
    const u32 n = w(st, 0x1c);
    w(st, 0x1c) = n + 1;
    w(st, 0x24 + n * 4) = shape ? u32(w(p8(shape), 0x18)) : 0u;
    return 0;
}

// @gow2 00136950  the effect `hash` made at m in the level (the current level for the while)
void shield_fx_at2(u8* level, const Mat4* m, u32 hash) {
    if (!hash) return;
    const bool pushed = level_push(level);
    if (void* def = engine::find_hashed(hash)) {
        engine::ObjClass* c22 = engine::class_by_type(22);
        orb::FxHandle2* fx = orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
        orb::fx_handle_construct_def_at2(fx, static_cast<const engine::ObjDef*>(def), 0, *m, nullptr, -1);
    }
    if (pushed) level_pop();
}

// @gow2 00136cf4  the nearest creature around the creature (within the definition's +0x38 radius, of its kind +0x14,
// categories by flags 0x40 / 0x80) found by shield_touch_report2: its handle in *out (0 without one); 0: none
s32 shield_find_target2(u8* s, u8* c, be<u32>* out) {
    u8* st = S();
    u8* d = def_of(s);
    w(st, 0x1c) = 0u;
    w(st, 0x20) = u32(w(d, 0x14));
    u8* inst = p8(w(c, 4));
    const Vec4 at4 = vec_at(inst, 0x50);
    const u16 df = h16(d, 0);
    CollQuery2& q = coll_query2();
    q._20 = 0u;
    q.report = shield_touch_report2;
    q._00 = ((df >> 6) & 1u) | ((df & 0x80) ? 2u : 0u);
    q._10[1] = addr_of(inst);
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const s32 n = level_touch_bounds2(f32(f(d, 0x38)) * 16.0f, u32(g_006b9ce8), at4);
    if (n == 0) return 0;
    const u32 count = w(st, 0x1c);
    f32 best = f(g_0056bc90, 0x28);
    u32 pick = 0;
    for (u32 i = u32(n) - 1; count > i; --i) {
        u8* o = p8(w(st, 0x24 + i * 4));
        const f32 dy = f32(f(o, 0x54)) - f32(at4.y);
        const f32 dx = f32(f(o, 0x50)) - f32(at4.x);
        const f32 dz = f32(f(o, 0x58)) - f32(at4.z);
        const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (d2 < best) {
            best = d2;
            pick = i;
        }
    }
    *out = ring_first_plain(p8(w(st, 0x24 + pick * 4)));
    return 1;
}

// @gow2 00136f34  a random point on the ring between rmin and rmax around c, dropped onto the ground within h of
// its height (no ground: c's height)
Vec4* shield_ring_point2(Vec4* out, f32 rmin, f32 rmax, f32 h, Vec4 c) {
    const f32 a = std::fmaf(engine::rng_next(&engine::g_rng), 6.28318548f, 0.0f);
    const f32 cs = math::sin_cos(a, 1);
    const f32 sn = math::sin_cos(a, 0);
    const f32 r = std::fmaf(engine::rng_next(&engine::g_rng), rmax - rmin, rmin);
    const f32 r0 = r * 0.0f;
    const f32 x = std::fmaf(cs, r, f32(c.x));
    const f32 z = std::fmaf(sn, r, f32(c.z));
    const f32 mid = r0 + f32(c.y);
    const f32 ww = r0 + f32(c.w);
    *out = Vec4{x, mid - h, z, ww};
    if (ground_hit(Vec4{x, h + mid, z, ww}, Vec4{x, mid - h, z, ww})) {
        *out = coll_hit2().point;
    } else {
        out->y = f32(c.y);
    }
    return out;
}

// @gow2 00137124  the first circling piece sent flying (to the head of the flying list) at a random speed of the
// target (+0x20 / +0x24): the definition's +0x18 effect at it, the holder's +0x24 sound. 0: none circling.
s32 shield_piece_launch2(u8* s) {
    const u32 head = w(s, 0x1270);
    if (!head) return 0;
    u8* x = p8(head);
    unlink(&w(s, 0x1270), x);
    w(x, 0x68) = u32(w(s, 0x1274));
    w(s, 0x1274) = head;
    u8* t = tgt_of(s);
    f(x, 0x60) = rand_range(f(t, 0x20), f(t, 0x24));
    shield_fx_at2(p8(w(s, 0x1298)), reinterpret_cast<const Mat4*>(p8(w(x, 0x70)) + 0x20), w(def_of(s), 0x18));
    if (u8* c = handle_actor(w(tgt_of(s), 0x10))) creature_play_hashed2(c, w(def_of(s), 0x24));
    return 1;
}

// @gow2 001372d0  a piece's speeds, reach and damping from the definition, then its hit points
void shield_piece_reset2(u8* x) {
    u8* d = def_of(shield_of(x));
    f(x, 0x5c) = f32(f(d, 0x68));
    f(x, 0x60) = rand_range(f(d, 0x78), f(d, 0x7c));
    d = def_of(shield_of(x));
    f(x, 0x7c) = f32(f(d, 0x6c)) * 16.0f;
    f(x, 0x74) = f32(f(d, 0x70));
    shield_piece_points2(x);
}

// @gow2 0013737c  a pulled piece's step: its direction (+0x20) cut down by the time over the time it takes to
// cover it (its length over +0x5c * 16); zero for a direction shorter than 0.001
Vec4* shield_piece_pull2(Vec4* out, u8* x, f32 dt) {
    *out = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    const f32 vx = f(x, 0x20), vy = f(x, 0x24), vz = f(x, 0x28);
    const f32 len = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    if (!(len > 0.001f)) return out;
    const f32 k = 1.0f - dt / (len / (f32(f(x, 0x5c)) * 16.0f));
    *out = Vec4{k * vx, k * vy, k * vz, k * f32(f(x, 0x2c))};
    return out;
}

// @gow2 00137414  the point of a handle: its creature's joint (model world joint, -1: the creature's slot 32), else
// its node's place; 0 (and a zero point) for none
s32 shield_point_of2(u32 h, s32 joint, Vec4* out) {
    if (h != 0) {
        u8* e = slot_of(h);
        if (u32(w(e, 0)) == h) {
            if (!(h & 0xe0000000u)) {
                if (u8* c = p8(w(e, 8))) {
                    if (joint == -1) {
                        // (fix: the table holds native pointers, as every other slot 32 caller reads it; it was
                        // read as 32-bit entries, so the Barbarian King's shield called 0x80200e10 and crashed)
                        alignas(16) Vec4 v;
                        void* const* vt = reinterpret_cast<bep<void* const>*>(c)->get();
                        reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[32])(&v, c, 1u);
                        *out = v;
                        return 1;
                    }
                    auto* model = ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc)));
                    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
                    const engine::Mat4& m = model->world_joints.get()[joint];
                    *out = Vec4{m.m[12], m.m[13], m.m[14], m.m[15]};
                    return 1;
                }
            }
            if (u8* n = p8(w(e, 4))) {
                const be<f32>* m = node_m(n);
                *out = Vec4{m[12], m[13], m[14], m[15]};
                return 1;
            }
        }
    }
    *out = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    return 0;
}

namespace {
// a creature's slot 32 (its point) into out
void creature_point(u8* c, be<f32>* v) {
    void* const* vt = reinterpret_cast<bep<void* const>*>(c)->get();   // (fix: native pointers, see above)
    reinterpret_cast<void (*)(be<f32>*, void*, u32)>(vt[32])(v, c, 1u);
}
}  // namespace

// @gow2 0013761c  (table 0x512c70) the shield's hit: with pieces circling, the definition's +0x20 effect where the
// hit lands on the shield's sphere (+8 * 16 from the target towards the hit) and the holder's +0x2c sound. Off
// (+4 bit 0): it all passes; with definition flag 0x20 and pieces circling: none passes. Else the shield's points
// take it; spent: with flag 2 and pieces circling they come back (def +0xc), the pieces to send back set (+0x32);
// still spent: with flag 8 the shield is hidden (slot 6). `out` gets what the shield took.
f32 shield_take_hit2(u8* s, f32 dmg, u32 r4, s32 move, Vec4 pos, be<f32>* out) {
    if (w(s, 0x1270)) {
        u8* holder = handle_actor(w(s, 0x1220));
        u8* t = tgt_of(s);
        f32 nx = f32(pos.x) - f32(f(t, 0)), ny = f32(pos.y) - f32(f(t, 4)), nz = f32(pos.z) - f32(f(t, 8));
        const f32 nw = f32(pos.w) - f32(f(t, 0xc));
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            nz *= k;
            nx *= k;
            ny *= k;
        }
        const f32 z0 = 0.0f;
        Mat4 m;
        const f32 a0 = nz - ny * z0, a1 = std::fmaf(nx, z0, -(nz * z0)), a2 = ny * z0 - nx;
        m.m[0] = a0;
        m.m[1] = a1;
        m.m[2] = a2;
        m.m[3] = z0;
        m.m[4] = std::fmaf(nz, a1, -(ny * a2));
        m.m[5] = std::fmaf(nx, a2, -(nz * a0));
        m.m[6] = std::fmaf(ny, a0, -(nx * a1));
        m.m[7] = z0;
        m.m[8] = nx;
        m.m[9] = ny;
        m.m[10] = nz;
        m.m[11] = nw;
        const f32 k = dfv(s, 8) * 16.0f;
        m.m[12] = std::fmaf(nx, k, f32(f(t, 0)));
        m.m[13] = std::fmaf(ny, k, f32(f(t, 4)));
        m.m[14] = std::fmaf(nz, k, f32(f(t, 8)));
        m.m[15] = std::fmaf(nw, k, f32(f(t, 0xc)));
        shield_fx_at2(p8(w(s, 0x1298)), &m, w(def_of(s), 0x20));
        // (the PS3 calls this without checking the holder)
        if (holder) creature_play_hashed2(holder, w(def_of(s), 0x2c));
    }
    f32 left = dmg;
    if (!(u32(w(s, 4)) & 1)) {
        if ((h16(def_of(s), 0) & 0x20) && w(s, 0x1270)) {
            left = 0.0f;
        } else {
            left = shield_base_take_hit2(s, dmg, r4, move, pos, out);
            if (f32(f(s, 8)) <= 0.0f) {
                u8* d = def_of(s);
                bool spent = true;
                if ((h16(d, 0) & 2) && w(s, 0x1270)) {
                    w(s, 0x12a8) = u32(sb(d, 0x32));
                    left = 0.0f;
                    f(s, 8) = f32(f(d, 0xc));
                    spent = f32(f(s, 8)) <= 0.0f;
                }
                if (spent && (h16(d, 0) & 8)) engine::vcall<void>(s, 6);
            }
        }
    }
    if (out) *out = std::fabs(dmg - left);
    return left;
}

// @gow2 0013796c  a piece let go of what it held: its holder's listener checked, the target handle and joint
// cleared (not solid any more)
void shield_piece_unhold2(u8* x) {
    u32 h = w(x, 0x50);
    u8* e = slot_of(h);
    if (u32(w(e, 0)) == h && w(e, 4) && !(h & 0xe0000000u)) {
        if (u8* c = p8(w(e, 8))) creature_listener_check2(c);
    }
    h = w(x, 0x50);
    if (h != 0 || s32(w(x, 0x54)) != -1) {
        w(x, 4) = u32(w(x, 4)) & ~0x800u;
        w(x, 0x54) = 0xffffffffu;
        w(x, 0x50) = 0u;
    }
    Vec4 v;
    if (shield_point_of2(0, -1, &v)) set_vec(x, 0x40, v);   // (the handle is 0: never)
}

// @gow2 00137ac8  a piece lifted for a throw: let go, flagged thrown (0x4008, not circling or solid), its target a
// random point on the ring r..2r around the target lowered by the definition's +0x64, its direction straight up
s32 shield_piece_lift2(u8* s, u8* x, f32 r) {
    shield_piece_unhold2(x);
    w(x, 4) = (u32(w(x, 4)) & ~0x801u) | 0x4008u;
    const f32 h = dfv(shield_of(x), 0x64) * 16.0f;
    Vec4 v;
    shield_ring_point2(&v, r, r + r, h, vec_at(tgt_of(s), 0));
    const f32 d64 = dfv(shield_of(x), 0x64);
    set_vec(x, 0x40, v.x, std::fmaf(d64, -16.0f, f32(v.y)), v.z, v.w);
    const f32 up = (dfv(shield_of(x), 0x64) + dfv(shield_of(x), 0x64)) * 16.0f;
    set_vec(x, 0x20, 0.0f, up, 0.0f, 0.0f);
    return 1;
}

// @gow2 00137bec  a piece's instance moved to p (taken off and put back unless it is hidden, +4 0x400)
void shield_piece_place2(u8* x, Vec4 p) {
    if (!(u32(w(x, 4)) & 0x400)) obj_deactivate(p8(w(x, 0x70)));
    u8* in = p8(w(x, 0x70));
    set_vec(in, 0x50, p);
    stamp_instance(in);
    if (!(u32(w(x, 4)) & 0x400)) obj_activate(p8(w(x, 0x70)));
}

// @gow2 00137dac  a piece made (the definition's +0x48 instance; 0 without one) for the target t at angle a: live,
// half of them turning the other way (0x1000), its target taken from t, its instance placed by t's creature (its
// joint, or its node raised by its slot 24 half height * 8) or at t's point, then out at its radius along the angle;
// its speeds reset and its ghost trail (if any) cleared
s32 shield_piece_start2(u8* x, u8* s, f32 a, u8* t) {
    const u32 hash = w(def_of(s), 0x48);
    if (!hash) return 0;
    engine::Instance* inst = engine::instance_from_hash2(hash);
    w(x, 0x70) = addr_of(inst);
    if (!inst) return 0;
    w(x, 4) = 1u;
    {
        const f32 r = engine::rng_next(&engine::g_rng);
        const f32 v = r + r + 0.0f;
        if (std::trunc(v) != 0.0f) w(x, 4) = u32(w(x, 4)) | 0x1000u;   // (fctiwz: |2r| < 2^31)
    }
    w(x, 0x6c) = addr_of(s);
    f(x, 0x80) = 0.0f;
    f(x, 8) = 0.0f;
    set_vec(x, 0x40, vec_at(t, 0));
    const u32 h = w(t, 0x10);
    const u32 j = w(t, 0x14);
    if (u32(w(x, 0x50)) != h || u32(w(x, 0x54)) != j) {
        w(x, 4) = u32(w(x, 4)) & ~0x800u;
        w(x, 0x50) = h;
        w(x, 0x54) = j;
    }
    Vec4 v;
    if (shield_point_of2(h, s32(j), &v)) set_vec(x, 0x40, v);
    f32 rad = f(t, 0x18);
    if (!(rad > 1.6f)) rad = 1.6f;
    f(x, 0x5c) = f32(f(t, 0x1c));
    f(x, 0x58) = rad;
    f(x, 0x60) = rand_range(f(t, 0x20), f(t, 0x24));
    // the instance's matrix
    f32 m[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                 f(t, 0), f(t, 4), f(t, 8), f(t, 0xc)};
    const u32 th = w(t, 0x10);
    u8* c = handle_actor(th);
    if (c) {
        const s32 tj = s32(w(t, 0x14));
        if (tj == -1) {
            const be<f32>* nm = node_m(p8(w(c, 4)));
            for (u32 k = 0; k < 16; ++k) m[k] = nm[k];
            const f32 half_h = engine::vcall<f32>(c, 24);
            m[12] = m[12] + 0.0f;
            m[15] = m[15] + 0.0f;
            m[13] = std::fmaf(half_h, 8.0f, m[13]);
            m[14] = m[14] + 0.0f;
        } else {
            auto* model = ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc)));
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            const engine::Mat4& jm = model->world_joints.get()[tj];
            for (u32 k = 0; k < 16; ++k) m[k] = jm.m[k];
        }
    }
    u8* in = p8(w(x, 0x70));
    for (u32 k = 0; k < 16; ++k) f(in, 0x20 + k * 4) = m[k];
    stamp_instance(in);
    f(x, 0x78) = a;
    const f32 cs = math::sin_cos(a, 1);
    const f32 sn = math::sin_cos(a, 0);
    const f32 sn2 = math::sin_cos(a, 0);
    set_vec(x, 0x20, cs, sn, sn2, 0.0f);
    in = p8(w(x, 0x70));
    const f32 r = f(x, 0x58);
    shield_piece_place2(x, Vec4{std::fmaf(r, cs, f32(f(in, 0x50))), std::fmaf(r, sn, f32(f(in, 0x54))),
                                std::fmaf(r, sn2, f32(f(in, 0x58))), std::fmaf(r, 0.0f, f32(f(in, 0x5c)))});
    in = p8(w(x, 0x70));
    set_vec(x, 0x10, vec_at(in, 0x50));
    set_vec(x, 0x30, 0.0f, 0.0f, 0.0f, 0.0f);
    shield_piece_reset2(x);
    if (GhostTrail* g = ghost_trail_of(p8(w(x, 0x70)))) w(reinterpret_cast<u8*>(g), 0x20) = 0u;
    return 1;
}

// @gow2 001383cc  a point for a scattered piece: from b along dir (flat; a random one when too short) turned by a
// random yaw and scaled; out of the rmin..rmax band around a it goes towards the middle of the band (from a to
// b + dir); then dropped onto the ground within hbase + hvar and raised by a random height of hbase / hvar
Vec4* shield_scatter_point2(Vec4* out, Vec4 a, Vec4 b, Vec4 dir, f32 rmin, f32 rmax, f32 scale, f32 hbase,
                            f32 hvar) {
    const f32 ax = a.x, ay = a.y, az = a.z, aw = a.w;
    const f32 bx = b.x, by = b.y, bz = b.z, bw = b.w;
    const f32 dx = dir.x, dy = dir.y, dz = dir.z, dw = dir.w;
    const f32 r = engine::rng_next(&engine::g_rng);
    Mat4 m;
    engine::mat_from_angles(0.0f, std::fmaf(r, 3.14159274f, -1.57079637f), 0.0f, &m);
    f32 vx, vy, vz, vw;
    const f32 len2 = std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f));
    if (len2 < 0.001f) {
        const f32 an = std::fmaf(engine::rng_next(&engine::g_rng), 6.28318548f, 0.0f);
        vx = math::sin_cos(an, 1);
        vz = math::sin_cos(an, 0);
        vy = 0.0f;
        vw = 0.0f;
    } else {
        const f32 len = std::sqrt(len2);
        vx = dx;
        vz = dz;
        vy = 0.0f;
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            vz = dz * k;
            vx = dx * k;
            vy = k * 0.0f;
        }
        vw = dw;
    }
    auto M = [&](u32 i) { return f32(m.m[i]); };
    const f32 ry = std::fmaf(vw, M(13), std::fmaf(vz, M(9), std::fmaf(vx, M(1), vy * M(5))));
    const f32 rx = std::fmaf(vw, M(12), std::fmaf(vz, M(8), std::fmaf(vx, M(0), vy * M(4))));
    const f32 rz = std::fmaf(vw, M(14), std::fmaf(vz, M(10), std::fmaf(vx, M(2), vy * M(6))));
    const f32 rw = std::fmaf(vw, M(15), std::fmaf(vz, M(11), std::fmaf(vx, M(3), vy * M(7))));
    f32 ox = std::fmaf(rx, scale, bx), oy = std::fmaf(ry, scale, by), oz = std::fmaf(rz, scale, bz);
    f32 ow = std::fmaf(rw, scale, bw);
    {
        const f32 ey = oy - ay, ex = ox - ax, ez = oz - az;
        const f32 dist = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
        if (dist < rmin || dist > rmax) {
            f32 px = (dx + bx) - ax, py = (dy + by) - ay, pz = (dz + bz) - az;
            f32 band = std::fmaf(rmin + rmax, 0.5f, -scale);
            const f32 pl = std::sqrt(std::fmaf(pz, pz, std::fmaf(px, px, py * py)));
            if (pl != 0.0f) {
                const f32 k = 1.0f / pl;
                pz *= k;
                px *= k;
                py *= k;
            }
            if (rmin >= band) band = rmin;
            if (!(band < rmax)) band = rmax;
            ox = std::fmaf(band, px, ax);
            oz = std::fmaf(band, pz, az);
            oy = std::fmaf(band, py, ay);
            ow = std::fmaf(band, (dw + bw) - aw, aw);
        }
    }
    const f32 hh = hbase + hvar;
    out->x = ox;
    out->y = oy + hh;
    out->z = oz;
    out->w = ow;
    if (ground_hit(Vec4{ox, oy + hh, oz, ow}, Vec4{ox, oy - hh, oz, ow})) {
        *out = coll_hit2().point;
    } else {
        out->y = ay;
    }
    const f32 lo = std::fmaf(hvar, -0.5f, hbase);
    const f32 hi = std::fmaf(hvar, 0.5f, hbase);
    out->y = f32(out->y) + std::fmaf(engine::rng_next(&engine::g_rng), hi - lo, lo);
    return out;
}

// @gow2 0013888c  a matrix at pos looking along dir (rows: side = up x dir, dir x side, dir, pos); identity at pos
// for a dir shorter than 0.001
Mat4* shield_look_matrix2(const Vec4* pos, const Vec4* dir, Mat4* out) {
    f32 x = dir->x, y = dir->y, z = dir->z;
    const f32 ww = dir->w;
    const f32 len2 = std::fmaf(z, z, std::fmaf(x, x, y * y));
    if (!(len2 > 0.001f)) {
        for (u32 k = 0; k < 12; ++k) out->m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
        out->m[12] = f32(pos->x);
        out->m[13] = f32(pos->y);
        out->m[14] = f32(pos->z);
        out->m[15] = 1.0f;
        out->m[12] = f32(pos->x);
        out->m[13] = f32(pos->y);
        out->m[14] = f32(pos->z);
        out->m[15] = f32(pos->w);
        return out;
    }
    const f32 len = std::sqrt(len2);
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        z *= k;
        x *= k;
        y *= k;
    }
    const f32 z0 = 0.0f;
    f32 sx = z - y * z0, sy = std::fmaf(x, z0, -(z * z0)), sz = y * z0 - x;
    const f32 sl = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
    if (sl != 0.0f) {
        const f32 k = 1.0f / sl;
        sz *= k;
        sx *= k;
        sy *= k;
    }
    out->m[0] = sx;
    out->m[1] = sy;
    out->m[2] = sz;
    out->m[3] = 0.0f;
    out->m[4] = std::fmaf(y, sz, -(z * sy));
    out->m[5] = std::fmaf(z, sx, -(x * sz));
    out->m[6] = std::fmaf(x, sy, -(y * sx));
    out->m[7] = 0.0f;
    out->m[8] = x;
    out->m[9] = y;
    out->m[10] = z;
    out->m[11] = ww;
    out->m[12] = f32(pos->x);
    out->m[13] = f32(pos->y);
    out->m[14] = f32(pos->z);
    out->m[15] = f32(pos->w);
    return out;
}

// @gow2 00138a60  a circling piece's direction: towards its circle (radius rr) around the target b from its place
// a, along the circle's tangent (its own turn, +4 0x1000, picked again when it is far) once near enough, turned by
// the step (speed +0x60 * 16 / rr * dt); its height a sine of its angle (+0x78, a quarter of the step a frame)
Vec4* shield_piece_orbit2(Vec4* out, u8* x, f32 dt, f32 rr, Vec4 a, Vec4 b) {
    const f32 p60 = f(x, 0x60);
    const f32 step = (p60 * 16.0f / rr) * dt;
    const f32 dx = f32(b.x) - f32(a.x), dz = f32(b.z) - f32(a.z);
    f32 hx = f(x, 0x30), hz = f(x, 0x38);
    {
        const f32 vy = f(x, 0x34);
        if (std::fmaf(hz, hz, std::fmaf(hx, hx, vy * vy)) < 0.001f) {
            u8* in = p8(w(x, 0x70));
            hx = f(in, 0x40);
            hz = f(in, 0x48);
        }
    }
    const f32 dx2 = dx * dx, dz2 = dz * dz;
    const f32 dist = std::sqrt((dx2 + 0.0f) + dz2);
    f32 q = dist / rr;
    if (q > 0.0f) q = q < 2.0f ? q - 1.0f : 1.0f;
    else q = 0.0f - 1.0f;
    f32 near = 1.0f - std::fabs(q);   // f2
    const f32 aq = 1.0f - near;
    f32 tx, ty, tz;   // the vector turned (x, ~0, z order as the PS3's row product)
    f32 ang;
    {
        const f32 t16 = dt * 16.0f;
        const f32 ex = hx - (f32(b.x) - f32(f(x, 0x10))) / t16;
        const f32 ey = 0.0f - (f32(b.y) - f32(f(x, 0x14))) / t16;
        const f32 ez = hz - (f32(b.z) - f32(f(x, 0x18))) / t16;
        const f32 dv = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
        const f32 reach = (std::fmaf(dv, 0.9f, (p60 + f32(f(x, 0x5c))) * 0.05f)) * 16.0f;
        if ((dist / reach) * aq < 1.0f) {
            ang = (u32(w(x, 4)) & 0x1000) ? -step : step;
            Mat4 m;
            engine::mat_from_angles(0.0f, ang, 0.0f, &m);
            f32 vx = f(x, 0x20), vy = f(x, 0x24), vz = f(x, 0x28);
            const f32 vw = f(x, 0x2c);
            const f32 l = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
            if (l != 0.0f) {
                const f32 k = 1.0f / l;
                vz *= k;
                vx *= k;
                vy *= k;
            }
            auto M = [&](u32 i) { return f32(m.m[i]); };
            tx = std::fmaf(vw, M(12), std::fmaf(vz, M(8), std::fmaf(vx, M(0), vy * M(4))));
            ty = std::fmaf(vw, M(15), std::fmaf(vz, M(11), std::fmaf(vx, M(3), vy * M(7))));
            tz = std::fmaf(vw, M(14), std::fmaf(vz, M(10), std::fmaf(vx, M(2), vy * M(6))));
            goto height;
        }
    }
    {
        const f32 z0 = 0.0f;
        f32 cx = std::fmaf(dx, hz, -(dz * hx));
        const f32 cy = dz * z0 - hz * z0, cz = std::fmaf(hx, z0, -(dx * z0));
        const f32 cl = std::sqrt(std::fmaf(cz, cz, std::fmaf(cy, cy, cx * cx)));
        if (cl != 0.0f) cx = cx * (1.0f / cl);
        f32 ux, uy, uz, uz2;
        if (cx < 0.0f) {
            w(x, 4) = u32(w(x, 4)) | 0x1000u;
            const f32 mdx = 0.0f - dx;
            uy = dx * z0 - dz * z0;   // f30
            ux = dz;                  // f29
            uz = mdx;                 // f28
            uz2 = mdx * mdx;
            near = near * (1.57079637f - step);
            const f32 l = std::sqrt(std::fmaf(uy, uy, dz2) + uz2);
            (void)l;
            goto turn_neg;
        turn_neg : {
            f32 a7 = uz, a13 = uy, a9 = ux;
            if (l != 0.0f) {
                const f32 k = 1.0f / l;
                a7 = uz * k;
                a9 = ux * k;
                a13 = uy * k;
            }
            ang = near;
            Mat4 m;
            engine::mat_from_angles(0.0f, ang, 0.0f, &m);
            auto M = [&](u32 i) { return f32(m.m[i]); };
            tx = std::fmaf(0.0f, M(12), std::fmaf(a7, M(8), std::fmaf(a9, M(0), a13 * M(4))));
            ty = std::fmaf(0.0f, M(15), std::fmaf(a7, M(11), std::fmaf(a9, M(3), a13 * M(7))));
            tz = std::fmaf(0.0f, M(14), std::fmaf(a7, M(10), std::fmaf(a9, M(2), a13 * M(6))));
        }
        } else {
            w(x, 4) = u32(w(x, 4)) & ~0x1000u;
            const f32 mdz = 0.0f - dz;
            uy = dz * z0 - dx * z0;   // f30
            ux = mdz;                 // f29
            uz = dx;                  // f28
            near = near * (step - 1.57079637f);
            const f32 l = std::sqrt(std::fmaf(uy, uy, mdz * mdz) + dx2);
            f32 a7 = uz, a13 = uy, a9 = ux;
            if (l != 0.0f) {
                const f32 k = 1.0f / l;
                a7 = uz * k;
                a9 = ux * k;
                a13 = uy * k;
            }
            ang = near;
            Mat4 m;
            engine::mat_from_angles(0.0f, ang, 0.0f, &m);
            auto M = [&](u32 i) { return f32(m.m[i]); };
            tx = std::fmaf(0.0f, M(12), std::fmaf(a7, M(8), std::fmaf(a9, M(0), a13 * M(4))));
            ty = std::fmaf(0.0f, M(15), std::fmaf(a7, M(11), std::fmaf(a9, M(3), a13 * M(7))));
            tz = std::fmaf(0.0f, M(14), std::fmaf(a7, M(10), std::fmaf(a9, M(2), a13 * M(6))));
        }
    }
height: {
    f32 an = std::fmaf(step, 0.25f, f32(f(x, 0x78)));
    if (an > 6.28318548f) an -= 6.28318548f;
    else if (an < 0.0f) an += 6.28318548f;
    f(x, 0x78) = an;
    const f32 yy = math::sin_cos(an, 0) * 0.5f;
    const f32 l = std::sqrt(std::fmaf(tz, tz, std::fmaf(tx, tx, yy * yy)));
    if (l == 0.0f) {
        *out = Vec4{tx, yy, tz, ty};
    } else {
        const f32 k = 1.0f / l;
        *out = Vec4{k * tx, yy * k, k * tz, ty};
    }
}
    return out;
}

// @gow2 00138f7c  a piece hidden (hide 1: taken off, +4 0x400, the definition's +0x4c effect) or shown again (0:
// turned to face its target, put back, the +0x50 effect); the effect at its instance
void shield_piece_show2(u8* x, s32 hide) {
    u32 fx = 0;
    if (hide) {
        if (!(u32(w(x, 4)) & 0x400)) {
            obj_deactivate(p8(w(x, 0x70)));
            w(x, 4) = u32(w(x, 4)) | 0x400u;
            fx = w(def_of(shield_of(x)), 0x4c);
        }
    } else if (u32(w(x, 4)) & 0x400) {
        u8* in = p8(w(x, 0x70));
        const Vec4 pos = vec_at(in, 0x50);
        Vec4 v;
        if (shield_point_of2(w(x, 0x50), s32(w(x, 0x54)), &v)) set_vec(x, 0x40, v);
        const Vec4 d{f32(f(x, 0x40)) - f32(pos.x), f32(f(x, 0x44)) - f32(pos.y), f32(f(x, 0x48)) - f32(pos.z),
                     f32(f(x, 0x4c)) - f32(pos.w)};
        Mat4 m;
        shield_look_matrix2(&pos, &d, &m);
        in = p8(w(x, 0x70));
        for (u32 k = 0; k < 16; ++k) f(in, 0x20 + k * 4) = f32(m.m[k]);
        stamp_instance(in);
        obj_activate(p8(w(x, 0x70)));
        fx = w(def_of(shield_of(x)), 0x50);
        w(x, 4) = u32(w(x, 4)) & ~0x400u;
    }
    u8* in = p8(w(x, 0x70));
    u8* level = p8(w(shield_of(x), 0x1298));
    shield_fx_at2(level, reinterpret_cast<const Mat4*>(node_m(in)), fx);
}

// @gow2 00139280  a piece scattered: let go, flagged 2 (not 4, 8, 0x200, 0x800, 0x1000), radius 1.6, speeds and
// reach from the definition (+0x84), the timer from +0x126c; its target where it is, or (with `away`) a scatter
// point between rmin and rmax from the target; shown again
s32 shield_piece_scatter2(u8* s, u8* x, f32 rmin, f32 rmax, s32 away) {
    shield_piece_unhold2(x);
    w(x, 4) = (u32(w(x, 4)) & ~0x1a0eu) | 2u;
    f(x, 0x58) = 1.6f;
    f(x, 0x5c) = dfv(s, 0x84);
    f(x, 0x7c) = dfv(s, 0x84) * 0.25f * 16.0f;
    f(x, 0x80) = f32(f(s, 0x126c));
    Vec4 v;
    if (away) {
        u8* d = def_of(shield_of(x));
        shield_scatter_point2(&v, vec_at(tgt_of(s), 0), vec_at(p8(w(x, 0x70)), 0x50), vec_at(x, 0x30), rmin, rmax,
                              f32(f(d, 0x84)) * 16.0f, f32(f(d, 0x88)) * 16.0f, f32(f(d, 0x8c)) * 16.0f);
    } else {
        v = vec_at(p8(w(x, 0x70)), 0x50);
    }
    set_vec(x, 0x40, v);
    shield_piece_show2(x, 0);
    return 1;
}

// @gow2 00139448  a shield set up for the creature of handle h (its data +8 +0xc the definition; none, or one that
// already has a listener: 0). Its holder is the creature (with flag 0x4000: the first of its rider's handles),
// its targets and values from the definition, then its +0x30 pieces started around it (those of the flying list,
// flag 0x800, scattered at once); a piece that fails empties it (0). The creature listens to it.
s32 shield_setup2(u8* s, u32 h) {
    u8* c = handle_actor(h);
    if (!c) return 0;
    u8* dd = p8(w(c, 8)) + 0xc;
    if (!w(dd, 0)) {
        w(s, 0x1278) = 0u;
        return 0;
    }
    u8* d = dd + u32(w(dd, 0));
    w(s, 0x1278) = addr_of(d);
    if (!d || w(c, 0x1c8)) return 0;
    u32 holder = h;
    if (h16(d, 0) & 0x4000) {
        const u32 rh = w(c, 0x1b8);
        if (!(rh & 0xe0000000u)) {
            u8* e = slot_of(rh);
            if (u32(w(e, 0)) == rh) {
                if (u8* r = p8(w(e, 8))) holder = ring_first_plain(p8(w(r, 4)));
            }
        }
    }
    w(s, 0x1220) = holder;
    d = def_of(s);
    w(s, 0x1224) = 0xffffffffu;
    f(s, 0x1228) = f32(f(d, 8)) * 16.0f;
    f(s, 0x122c) = f32(f(d, 0x68));
    f(s, 0x1230) = f32(f(d, 0x78));
    f(s, 0x1234) = f32(f(d, 0x7c));
    w(s, 0x12a0) = addr_of(s + 0x1210);
    w(s, 4) = 0u;
    const u16 df = h16(def_of(s), 0);
    w(s, 4) = ((df & 0x200) ? 8u : 0u) | ((df & 0x400) ? 0x10u : 0u);
    w(s, 0x1294) = u32(w(def_of(s), 0x10));
    u8* level = level_of_instance(p8(w(c, 4)));
    d = def_of(s);
    w(s, 0xc) = u32(w(s, 0x1294));
    w(s, 0x1298) = addr_of(level);
    f(s, 8) = f32(f(d, 0xc));
    w(s, 0x1264) = 0x20u;
    f(s, 0x1290) = f32(f(d, 4));
    w(s, 0x12a8) = 0u;
    w(s, 0x126c) = 0u;
    w(s, 0x1260) = 0u;
    w(s, 0x1268) = 0u;
    w(s, 0x1270) = 0u;
    w(s, 0x1274) = 0u;
    const bool flying = (h16(d, 0) & 0x800) != 0;
    be<u32>* list = flying ? &w(s, 0x1274) : &w(s, 0x1270);
    s32 n = sb(d, 0x30);
    s32 ok = 1;
    while (n != 0) {
        --n;
        ok = shield_piece_take2(s, list);
        if (ok) {
            u8* x = p8(*list);
            const f32 a = std::fmaf(engine::rng_next(&engine::g_rng), 6.28318548f, 0.0f);
            ok = shield_piece_start2(x, s, a, tgt_of(s));
            if (ok && flying) {
                x = p8(*list);
                u8* dx = def_of(s);
                Vec4 v;
                shield_ring_point2(&v, f32(f(dx, 0x3c)) * 16.0f, f32(f(dx, 0x40)) * 16.0f,
                                   dfv(shield_of(x), 0x88) * 16.0f, vec_at(x, 0x40));
                shield_piece_place2(x, v);
                dx = def_of(s);
                shield_piece_scatter2(s, p8(*list), f32(f(dx, 0x3c)) * 16.0f, f32(f(dx, 0x40)) * 16.0f, 1);
            }
        }
        if (!ok) {
            shield_empty2(s);
            return 0;
        }
    }
    w(s, 4) = (u32(w(s, 4)) & ~1u) | (h16(def_of(s), 0) & 1u);
    w(c, 0x1c8) = addr_of(s);
    shield_listen2(s, c, handle_actor(w(c, 0x1b8)));
    return ok;
}

// @gow2 00139938  the shield moved from the creature c to the creature o: with o's definition (its data +8 +0xc)
// the targets and values are o's (the holder: its first handle, or with flag 0x4000 its rider's) and the pieces
// reset (scattered ones scattered again); then the holder is o's first handle, o listens to the shield and c not
// any more
s32 shield_rehome2(u8* s, u8* c, u8* o) {
    u8* dd = p8(w(o, 8)) + 0xc;
    u8* d = w(dd, 0) ? dd + u32(w(dd, 0)) : nullptr;
    if (d) {
        u8* r = o;
        if (h16(d, 0) & 0x4000) {
            const u32 rh = w(o, 0x1b8);
            if (!(rh & 0xe0000000u)) {
                u8* e = slot_of(rh);
                if (u32(w(e, 0)) == rh && w(e, 8)) r = p8(w(e, 8));
            }
        }
        w(s, 0x1220) = ring_first_plain(p8(w(r, 4)));
        f(s, 0x1228) = f32(f(d, 8)) * 16.0f;
        f(s, 0x122c) = f32(f(d, 0x68));
        f(s, 0x1230) = f32(f(d, 0x78));
        f(s, 0x1234) = f32(f(d, 0x7c));
        w(s, 0xc) = u32(w(d, 0x10));
        f(s, 8) = f32(f(d, 0xc));
        f(s, 0x1290) = f32(f(d, 4));
        w(s, 0x1278) = addr_of(d);
        for (const u32 off : {0x1270u, 0x1274u}) {
            for (u32 k = w(s, off); k; k = w(p8(k), 0x68)) {
                u8* x = p8(k);
                shield_piece_reset2(x);
                if (u32(w(x, 4)) & 2) {
                    u8* sx = shield_of(x);
                    shield_piece_scatter2(sx, x, dfv(sx, 0x3c) * 16.0f, dfv(sx, 0x40) * 16.0f, 1);
                }
            }
        }
    }
    w(s, 0x1220) = ring_first_plain(p8(w(o, 4)));
    w(s, 0x1224) = 0xffffffffu;
    w(o, 0x1c8) = addr_of(s);
    w(c, 0x1c8) = 0u;
    return 1;
}

// @gow2 00139c20  a thrown piece back at the shield (a thrown shield, or a piece flagged 4 / 0x4000): while the
// shield holds its throw (+4 4) the piece is dropped when thrown (0x2000) or stops holding (when none holds any more,
// the shield's 2 / 4 go); else it is put at the target, shown, and its target set on the throw ring. 0: nothing.
s32 shield_piece_return2(u8* s, u8* x) {
    const u32 sf = w(s, 4);
    if (!(sf & 2) && !(u32(w(x, 4)) & 0x4004)) return 0;
    if (sf & 4) {
        const u32 pf = w(x, 4);
        if (pf & 0x4000) {
            w(x, 4) = pf | 0x2000u;
            return 1;
        }
        w(x, 4) = pf & ~4u;
        for (u32 k = w(s, 0x1274); k; k = w(p8(k), 0x68))
            if (u32(w(p8(k), 4)) & 4) return 1;
        w(s, 4) = u32(w(s, 4)) & ~6u;
        return 1;
    }
    shield_piece_place2(x, vec_at(tgt_of(s), 0));
    shield_piece_show2(x, 0);
    const f32 h = dfv(shield_of(x), 0x64) * 16.0f;
    u8* t = tgt_of(s);
    const f32 r = f(s, 0x12a4);
    Vec4 v;
    shield_ring_point2(&v, r, r + r, h, Vec4{f(t, 0), h + f32(f(x, 0x44)), f(t, 8), f(t, 0xc)});
    set_vec(x, 0x40, v.x, f32(v.y) - h, v.z, v.w);
    w(x, 4) = u32(w(x, 4)) & ~0x800u;
    return 1;
}

// @gow2 00139e80  a flying piece reached its target: a thrown one comes back first; with definition byte +0x44 bit
// 6 its target creature takes a hit (no damage, the definition's +0x58 move, team by bits 4 / 5); then it is solid
void shield_piece_arrive2(u8* x) {
    if (u32(w(x, 4)) & 0x4004) shield_piece_return2(shield_of(x), x);
    u8* d = def_of(shield_of(x));
    const u8 b = d[0x44];
    if (b & 0x40) {
        const u32 h = w(x, 0x50);
        if (!(h & 0xe0000000u)) {
            u8* e = slot_of(h);
            if (u32(w(e, 0)) == h) {
                if (u8* c = p8(w(e, 8))) {
                    const u32 team = ((b >> 4) & 1u) | ((b & 0x20) ? 2u : 0u);
                    hv_take_hit2(0.0f, p8(w(c, 0x1c0)), addr_of(x), 0u, s32(w(d, 0x58)), -1, 0u,
                                 Vec4{0.0f, 0.0f, 0.0f, 0.0f}, team, 0u);
                }
            }
        }
    }
    w(x, 4) = u32(w(x, 4)) | 0x800u;
}

// @gow2 00139fd8  a piece sent at the creature of handle h: its points reset, shown, its target the creature's point
// (joint -1), speeds from the definition (+0x68) and the shield's target, its radius the definition's +0x34 * 16
// with flag 0x100 (at least 1.6, circling) else 1.6 (not circling); the creature listens to the piece
void shield_piece_send2(u8* s, u8* x, u32 h) {
    shield_piece_points2(x);
    w(x, 4) = u32(w(x, 4)) & ~0x802u;
    shield_piece_show2(x, 0);
    if (u32(w(x, 0x50)) != h || s32(w(x, 0x54)) != -1) {
        w(x, 4) = u32(w(x, 4)) & ~0x800u;
        w(x, 0x54) = 0xffffffffu;
        w(x, 0x50) = h;
    }
    Vec4 v;
    if (shield_point_of2(h, -1, &v)) set_vec(x, 0x40, v);
    f(x, 0x5c) = dfv(s, 0x68);
    u8* t = tgt_of(s);
    f(x, 0x60) = rand_range(f(t, 0x20), f(t, 0x24));
    u8* d = def_of(s);
    if (h16(d, 0) & 0x100) {
        f32 r = f32(f(d, 0x34)) * 16.0f;
        if (!(r > 1.6f)) r = 1.6f;
        f(x, 0x58) = r;
        w(x, 4) = u32(w(x, 4)) | 1u;
    } else {
        f(x, 0x58) = 1.6f;
        w(x, 4) = u32(w(x, 4)) & ~1u;
    }
    u8* c = nullptr;   // (the PS3 writes through a missing creature: address 0x1c8)
    if (!(h & 0xe0000000u)) {
        u8* e = slot_of(h);
        if (u32(w(e, 0)) == h) c = p8(w(e, 8));
    }
    if (c) w(c, 0x1c8) = addr_of(x);
}

// @gow2 0013a210  a circling piece sent at the nearest creature around c (shield_find_target2): launched, then at
// it (or, with no creature in the found one, scattered). 0: no creature or no piece.
s32 shield_send_one2(u8* s, u8* c) {
    be<u32> h;
    if (!shield_find_target2(s, c, &h)) return 0;
    if (!shield_piece_launch2(s)) return 0;
    if (u32(h) == 0) {
        u8* d = def_of(s);
        return shield_piece_scatter2(s, p8(w(s, 0x1274)), f32(f(d, 0x3c)) * 16.0f, f32(f(d, 0x40)) * 16.0f, 1);
    }
    shield_piece_send2(s, p8(w(s, 0x1274)), h);
    return 1;
}

// @gow2 0013a2e8  a flying piece (not one to drop, 0x2000) brought back to circling: moved to the circling list,
// circling (1; not 2, 4, 8, 0x200, 0x800, 0x1000), shown, speeds reset, its target the shield's, the move back
// (+0x1294), the definition's +0x1c effect and the holder's +0x28 sound. 0: not a flying piece.
s32 shield_piece_recall2(u8* s, u8* x) {
    if (!x || (u32(w(x, 4)) & 0x2000)) return 0;
    if (!unlink(&w(s, 0x1274), x)) return 0;
    w(x, 0x68) = u32(w(s, 0x1270));
    w(s, 0x1270) = addr_of(x);
    w(x, 4) = (u32(w(x, 4)) & ~0x1a0eu) | 1u;
    shield_piece_show2(x, 0);
    shield_piece_reset2(x);
    u8* t = tgt_of(s);
    set_vec(x, 0x40, vec_at(t, 0));
    const u32 h = w(t, 0x10), j = w(t, 0x14);
    if (u32(w(x, 0x50)) != h || u32(w(x, 0x54)) != j) {
        w(x, 4) = u32(w(x, 4)) & ~0x800u;
        w(x, 0x50) = h;
        w(x, 0x54) = j;
    }
    Vec4 v;
    if (shield_point_of2(h, s32(j), &v)) set_vec(x, 0x40, v);
    f32 r = f(t, 0x18);
    if (!(r > 1.6f)) r = 1.6f;
    f(x, 0x58) = r;
    f(x, 0x5c) = f32(f(t, 0x1c));
    f(x, 0x60) = rand_range(f(t, 0x20), f(t, 0x24));
    w(s, 0xc) = u32(w(s, 0x1294));
    shield_fx_at2(p8(w(s, 0x1298)), reinterpret_cast<const Mat4*>(p8(w(x, 0x70)) + 0x20), w(def_of(s), 0x1c));
    if (u8* c = handle_actor(w(tgt_of(s), 0x10))) creature_play_hashed2(c, w(def_of(s), 0x28));
    return 1;
}

// @gow2 0013bbac  a piece's frame: its target point brought up to date, its timer run down; a piece whose holder is
// gone gets 0x200 and the definition's +0x60 time. Hidden: put at the target, unturned (0). Else it is pulled
// towards its goal (the target plus its circling / pulled offset) by speed +0x5c, its sideways speed +0x60 kept
// along the plane across, damped by +0x74 (raised at once, lowered by def +0x74), turned half way to look along its
// path, and its ghost trail run; near enough to its target (+0x7c) it arrives. Returns its solid flag (0x800).
s32 shield_piece_frame2(u8* x, f32 dt) {
    {
        Vec4 v;
        if (shield_point_of2(w(x, 0x50), s32(w(x, 0x54)), &v)) set_vec(x, 0x40, v);
    }
    f32 tm = f32(f(x, 0x80)) - dt;
    const f32 Tx = f(x, 0x40), Ty = f(x, 0x44), Tz = f(x, 0x48), Tw = f(x, 0x4c);
    if (tm < 0.0f) tm = 0.0f;
    f(x, 0x80) = tm;
    u32 fl = w(x, 4);
    if (!(fl & 0x200) && w(x, 0x50)) {
        const u32 h = w(x, 0x50);
        u8* e = slot_of(h);
        if (!(u32(w(e, 0)) == h && w(e, 4))) {
            w(x, 4) = fl | 0x200u;
            f(x, 0x80) = dfv(shield_of(x), 0x60);
            fl = w(x, 4);
        }
    }
    if (fl & 0x400) {
        shield_piece_place2(x, Vec4{Tx, Ty, Tz, Tw});
        u8* in = p8(w(x, 0x70));
        for (u32 k = 0; k < 12; ++k) f(in, 0x20 + k * 4) = (k % 5 == 0) ? 1.0f : 0.0f;
        set_vec(in, 0x50, Tx, Ty, Tz, Tw);
        stamp_instance(in);
        return 0;
    }
    u8* in = p8(w(x, 0x70));
    const f32 Cx = f(x, 0x20), Cy = f(x, 0x24), Cz = f(x, 0x28), Cw = f(x, 0x2c);
    const f32 Px = f(in, 0x50), Py = f(in, 0x54), Pz = f(in, 0x58), Pw = f(in, 0x5c);
    f32 Ox = 0.0f, Oy = 0.0f, Oz = 0.0f, Ow = 0.0f;   // the offset from the target
    f32 Dx = 0.0f, Dy = 0.0f, Dz = 0.0f;              // the direction
    if (fl & 1) {
        Vec4 v;
        shield_piece_orbit2(&v, x, dt, f(x, 0x58), Vec4{Px, Py, Pz, Pw}, Vec4{Tx, Ty, Tz, Tw});
        const f32 r = f(x, 0x58);
        Ox = r * f32(v.x);
        Ow = r * f32(v.w);
        Oz = r * f32(v.z);
        Oy = r * f32(v.y);
        Dz = v.z;
        Dy = v.y;
        Dx = v.x;
        set_vec(x, 0x20, v);
    } else if (fl & 8) {
        Vec4 v;
        shield_piece_pull2(&v, x, dt);
        Ow = v.w;
        Oz = v.z;
        Oy = v.y;
        Ox = v.x;
        set_vec(x, 0x20, v);
    }
    const f32 ey = (Ty + Oy) - Py, ex = (Tx + Ox) - Px, ez = (Tz + Oz) - Pz;
    f32 dist = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
    f32 inv;
    if (std::fabs(dist) < 0.001f) {
        dist = 0.001f;
        inv = 999.999939f;
    } else {
        inv = 1.0f / dist;
    }
    const f32 q = dist / f32(f(x, 0x58));
    f32 s1 = q * 0.5f;
    f32 s0;
    if (s1 <= 0.0f) {
        s1 = 0.0f;
        s0 = 1.0f - s1;
    } else if (s1 < 1.0f) {
        s0 = 1.0f - s1;
    } else {
        s0 = 0.0f;
        s1 = 1.0f;
    }
    {
        u8* d = def_of(shield_of(x));
        const f32 k = std::fmaf(s1, f32(f(d, 0x70)), s0 * f32(f(d, 0x80)));
        if (k > f32(f(x, 0x74))) {
            f(x, 0x74) = k;
        } else {
            const f32 d74 = f(d, 0x74);
            f(x, 0x74) = std::fmaf(f32(f(x, 0x74)), d74, k * (1.0f - d74));
        }
    }
    f32 near, far;
    if (q <= 0.0f) {
        far = 1.0f - 0.0f;
        near = 0.0f;
    } else if (q < 1.0f) {
        far = 1.0f - q;
        near = q;
    } else {
        far = 0.0f;
        near = 1.0f;
    }
    const f32 Nx = ex * inv, Nz = ez * inv, Ny = ey * inv;
    const f32 z0 = 0.0f;
    f32 Sy = std::fmaf(Nz, z0, -(Nx * z0)), Sx = Ny * z0 - Nz, Sz = Nx - Ny * z0;
    {
        const f32 l = std::sqrt(std::fmaf(Sz, Sz, std::fmaf(Sx, Sx, Sy * Sy)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            Sz *= k;
            Sx *= k;
            Sy *= k;
        }
    }
    const f32 Wy = std::fmaf(Nx, Sz, -(Nz * Sx));
    const f32 Wx = std::fmaf(Nz, Sy, -(Ny * Sz));
    const f32 Wz = std::fmaf(Ny, Sx, -(Nx * Sy));
    const f32 sd = std::fmaf(Sz, Dz, std::fmaf(Sx, Dx, Sy * Dy));
    const f32 wd = std::fmaf(Wz, Dz, std::fmaf(Wx, Dx, Wy * Dy));
    f32 Ry = std::fmaf(Wy, wd, sd * Sy), Rx = std::fmaf(Wx, wd, sd * Sx), Rz = std::fmaf(Wz, wd, sd * Sz);
    {
        const f32 l = std::sqrt(std::fmaf(Rz, Rz, std::fmaf(Rx, Rx, Ry * Ry)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            Rz *= k;
            Rx *= k;
            Ry *= k;
        }
    }
    const f32 pull = near * f32(f(x, 0x5c));
    const f32 p60 = f(x, 0x60);
    const f32 Nw = (((Tw + Ow) - Pw) * inv);
    const f32 Rw = (std::fmaf(wd, 0.0f, sd * 0.0f) * far) * p60;
    const f32 ax = Rx * far * p60, ay = Ry * far * p60, az = Rz * far * p60;
    // the velocity damped, then the pull and the sideways speed mixed in
    const f32 damp = f(x, 0x74);
    f32 Vx = damp * f32(f(x, 0x30)), Vy = damp * f32(f(x, 0x34)), Vz = damp * f32(f(x, 0x38));
    f32 Vw = damp * f32(f(x, 0x3c));
    set_vec(x, 0x30, Vx, Vy, Vz, Vw);
    const f32 und = 1.0f - f32(f(x, 0x74));
    Vw = std::fmaf(std::fmaf(Nw, pull, Rw), und, Vw);
    Vy = std::fmaf(std::fmaf(Ny, pull, ay), und, Vy);
    Vx = std::fmaf(std::fmaf(Nx, pull, ax), und, Vx);
    Vz = std::fmaf(std::fmaf(Nz, pull, az), und, Vz);
    const f32 t16 = dt * 16.0f;
    const Vec4 np{std::fmaf(t16, Vx, Px), std::fmaf(t16, Vy, Py), std::fmaf(t16, Vz, Pz), std::fmaf(t16, Vw, Pw)};
    set_vec(x, 0x30, Vx, Vy, Vz, Vw);
    f32 lag = 0.0f, div = 0.01f;
    if (!(q < 0.01f)) {
        lag = q - 1.0f;
        div = q;
        if (lag < 0.0f) lag = 0.0f;
    }
    // the way it looks: its offset against its circling direction, over the distance, plus its velocity
    const f32 r58 = f(x, 0x58);
    const Vec4 look{std::fmaf(lag, Vx, (Ox - Cx * r58) / div) * 0.5f, std::fmaf(lag, Vy, (Oy - Cy * r58) / div) * 0.5f,
                    std::fmaf(lag, Vz, (Oz - Cz * r58) / div) * 0.5f,
                    std::fmaf(lag, Vw, (Ow - Cw * r58) / div) * 0.5f};
    in = p8(w(x, 0x70));
    Mat4 cur;
    for (u32 k = 0; k < 16; ++k) cur.m[k] = f32(f(in, 0x20 + k * 4));
    Mat4 to;
    shield_look_matrix2(&np, &look, &to);
    alignas(16) be<f32> qa[4], qb[4], qo[4];
    in = p8(w(x, 0x70));
    math::mat3_to_quat(qa, &f(in, 0x20));
    math::mat3_to_quat(qb, to.m);
    math::quat_slerp(0.5f, 0.0f, qo, qa, qb);
    f32 qx = qo[0], qy = qo[1], qz = qo[2], qw = qo[3];
    {
        const f32 l = std::sqrt(std::fmaf(qw, qw, std::fmaf(qz, qz, std::fmaf(qx, qx, qy * qy))));
        if (l != 0.0f) {
            qy = qy / l;
            qz = qz / l;
            qw = qw / l;
            qx = qx / l;
        }
    }
    {
        const f32 z2 = qz + qz, y2 = qy + qy, x2 = qx + qx;
        const f32 zz = qz * z2, yy = qy * y2, xx = qx * x2, wx = qw * x2, wz = qw * z2, xz = qx * z2, wy = qw * y2;
        const f32 yz = qy * z2, xy = qx * y2;
        in = p8(w(x, 0x70));
        set_vec(in, 0x20, 1.0f - (zz + yy), wz + xy, xz - wy, 0.0f);
        set_vec(in, 0x30, xy - wz, 1.0f - (zz + xx), yz + wx, 0.0f);
        set_vec(in, 0x40, xz + wy, yz - wx, 1.0f - (yy + xx), 0.0f);
        set_vec(in, 0x50, to.m[12], to.m[13], to.m[14], to.m[15]);
        stamp_instance(in);
    }
    (void)cur;
    set_vec(x, 0x10, Tx, Ty, Tz, Tw);
    if (GhostTrail* g = ghost_trail_of(p8(w(x, 0x70)))) ghost_trail_frame2(g);
    u32 r = w(x, 4);
    if (!(r & 0x800)) {
        const f32 ol = std::sqrt(std::fmaf(Oz, Oz, std::fmaf(Ox, Ox, Oy * Oy)));
        if ((dist - ol) - p60 <= f32(f(x, 0x7c))) {
            shield_piece_arrive2(x);
            r = w(x, 4);
        }
    }
    return s32(r & 0x800);
}

// @gow2 0013c918  the shield's frame: the holder listens again (to the sub-listener); the default and the current
// target's points brought up to date; the circling pieces follow the target (and are shown / hidden by flag 8
// once solid); the flying ones fly: one that arrived with no creature to hold comes back as the shield says (with
// definition flag 0x1000 and its timer out: sent at the nearest creature) or is scattered again; one whose holder
// died times out and is then scattered (def +0x44 bit 2) or recalled, or (flag 0x2000) dropped back to the ground.
// Pieces flagged 0x2000 are dropped; the pieces to send back (+0x12a8) go at the holder's neighbours. No circling
// piece left: the move is any (-1).
void shield_frame2(u8* s, f32 dt) {
    u8* holder = handle_actor(w(s, 0x1220));
    if (holder) shield_listen2(s, holder, handle_actor(w(holder, 0x1b8)));
    {
        Vec4 v;
        if (tgt_of(s) != s + 0x1210 && shield_point_of2(w(s, 0x1220), s32(w(s, 0x1224)), &v)) set_vec(s, 0x1210, v);
        u8* t = tgt_of(s);
        if (shield_point_of2(w(t, 0x10), s32(w(t, 0x14)), &v)) set_vec(tgt_of(s), 0, v);
    }
    for (u32 k = w(s, 0x1270); k; k = w(p8(k), 0x68)) {
        u8* x = p8(k);
        u8* t = tgt_of(s);
        set_vec(x, 0x40, vec_at(t, 0));
        const u32 h = w(t, 0x10), j = w(t, 0x14);
        if (u32(w(x, 0x50)) != h || u32(w(x, 0x54)) != j) {
            w(x, 4) = u32(w(x, 4)) & ~0x800u;
            w(x, 0x50) = h;
            w(x, 0x54) = j;
        }
        Vec4 v;
        if (shield_point_of2(h, s32(j), &v)) set_vec(x, 0x40, v);
        f32 r = f(t, 0x18);
        if (!(r > 1.6f)) r = 1.6f;
        f(x, 0x58) = r;
        if (shield_piece_frame2(x, dt))
            shield_piece_show2(x, w(x, 0x50) ? s32((u32(w(s, 4)) >> 3) & 1) : 0);
    }
    for (u32 k = w(s, 0x1274); k;) {
        u8* x = p8(k);
        u32 next = 0;
        bool have_next = false;
        if (shield_piece_frame2(x, dt)) {
            if (w(x, 0x50)) {
                shield_piece_show2(x, s32(u32(w(s, 4)) & 0x10));
            } else if (u32(w(x, 4)) & 2) {
                if ((h16(def_of(s), 0) & 0x1000) && f32(f(x, 0x80)) == 0.0f) {
                    be<u32> h;
                    if (shield_find_target2(s, holder, &h)) shield_piece_send2(s, x, h);
                }
                if (u32(w(x, 4)) & 2) {
                    u8* d = def_of(s);
                    Vec4 v;
                    shield_scatter_point2(&v, vec_at(tgt_of(s), 0), vec_at(p8(w(x, 0x70)), 0x50), vec_at(x, 0x30),
                                          f32(f(d, 0x3c)) * 16.0f, f32(f(d, 0x40)) * 16.0f,
                                          f32(f(x, 0x5c)) * 16.0f, dfv(shield_of(x), 0x88) * 16.0f,
                                          dfv(shield_of(x), 0x8c) * 16.0f);
                    set_vec(x, 0x40, v);
                    w(x, 4) = u32(w(x, 4)) & ~0x800u;
                }
            }
        }
        if (u32(w(x, 4)) & 0x200) {
            if (!(f32(f(x, 0x80)) > 0.0f)) {
                shield_piece_unhook2(x);
                next = w(x, 0x68);
                have_next = true;
                u8* d = def_of(s);
                if (d[0x44] & 4) shield_piece_scatter2(s, x, f32(f(d, 0x3c)) * 16.0f, f32(f(d, 0x40)) * 16.0f, 1);
                else shield_piece_recall2(s, x);
            } else if (h16(def_of(s), 0) & 0x2000) {
                shield_piece_show2(x, 0);
                shield_piece_unhold2(x);
                set_vec(x, 0x40, f32(f(x, 0x40)) + 0.0f, f32(f(x, 0x44)) + 16.0f, f32(f(x, 0x48)) + 0.0f,
                        f32(f(x, 0x4c)) + 0.0f);
            }
        }
        k = have_next ? next : u32(w(x, 0x68));
    }
    for (u32 i = 0; i < u32(w(s, 0x1268)); ++i) {
        u8* x = piece_at(s, i);
        if (u32(w(x, 4)) & 0x2000) shield_piece_drop2(s, x);
    }
    u8* c = handle_actor(w(s, 0x1220));
    if (w(s, 0x12a8) && w(s, 0x1270)) {
        for (u32 j = 0;;) {
            shield_send_one2(s, c);
            ++j;
            if (!(u32(w(s, 0x12a8)) > j) || !w(s, 0x1270)) break;
        }
    }
    w(s, 0x12a8) = 0u;
    if (!w(s, 0x1270)) w(s, 0xc) = 0xffffffffu;
}

// @gow2 0013d058  (the class-4 handle's callback) the shield's frame on its holder's time (the frame step without
// a holder, only while +4 0x10 says to keep going); hidden (slot 6) once it has no holder or (0x10) no pieces
void shield_handle_frame2(engine::C4Obj* h) {
    u8* s = p8(w(reinterpret_cast<u8*>(h), 0x50));
    u8* holder = handle_actor(w(s, 0x1220));
    if (holder) {
        shield_frame2(s, engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(holder, 4))), 0));
    } else if (u32(w(s, 4)) & 0x10) {
        shield_frame2(s, f32(g_0056bafc[0]) * f32(g_0056baf0));
    } else {
        engine::vcall<void>(s, 6);
        return;
    }
    if (u32(w(s, 4)) & 0x10) {
        if (w(s, 0x1260) == 0) engine::vcall<void>(s, 6);
    } else if (!holder) {
        engine::vcall<void>(s, 6);
    }
}

// @gow2 003b6894  (table 0x512c70 slot 4) the shield's destructor: its node taken off the SC_Shield list and given
// back to the node pool
void shield_dtor2(u8* s) {
    w(s, 0) = addr_of(&kShieldVt2);
    u8* head = S();
    u8* n = nullptr;
    for (u32 k = w(head, 0); k != addr_of(head); k = w(p8(k), 0)) {
        if (u32(w(p8(k), 8)) == addr_of(s)) {
            n = p8(k);
            break;
        }
    }
    // (the PS3 unlinks address 0 when the shield is not on the list)
    if (!n) return;
    w(p8(w(n, 4)), 0) = u32(w(n, 0));
    w(p8(w(n, 0)), 4) = u32(w(n, 4));
    w(n, 0) = 0u;
    w(n, 4) = 0u;
    mem::pool_free(mem::g_heaps.pool_12.get(), n);
}

// @gow2 003b693c  (slot 5) the destructor, then the shield given back to its pool
void shield_destroy2(u8* s) {
    shield_dtor2(s);
    shield_free2(s);
}

// @gow2 0013a5d4  SCR_Shield's run (registered in game_init.cpp; it always ends at once). Command 0 (the record's
// +0x14) makes a shield for the creature of the handle (+0x64), in its level: on the SC_Shield list, set up (failing:
// destroyed), run by a class-4 handle. Other commands go to the shield the creature listens to (+0x1c8):
//   1 hide it  2 / 3 off / on (+4 bit 0)  4 its move (+0x15)  5 the most pieces (at most 32)  6 that many pieces
//   started around it  7 / 8 that many flying pieces (7: at the nearest creature, else out to a ring around the
//   target, offset by the halves +0x16..)  9 that many dropped  10 that many lifted (+0x10 radius)  11 launched and
//   scattered  12 sent at neighbours  13 recalled  14 / 15 pieces sent to a point by the creature (15: a joint of
//   its first handle, +0x1c) or (17, while thrown) thrown round the target  16 scattered round the shield's own
//   target  17 thrown (+0x10 radius)  18 holding its throw  19 / 20 the lists (+0x15 bits) shown / hidden
//   21 every piece flagged thrown  22 the piece timer  23 / 24 / 25 moved to the creature's rider / mount / the hero
//   26 let go of its holder.
// Commands 0x1b / 0x1c go to a piece the creature listens to: 0x1b its holder dead (+0x10 its time), 0x1c dropped.
void scr_shield2(engine::C4Obj* co) {
    u8* o = reinterpret_cast<u8*>(co);
    u8* c = handle_actor(w(o, 0x64));
    u8* rec = p8(w(o, 0x6c));
    const u8 cmd = rec[0x14];
    auto end = [&] { at<be<s16>>(o, 0x2a) = -1; };
    if (cmd == 0) {
        if (!c) {   // (the PS3 reads through a missing creature)
            end();
            return;
        }
        u8* level = level_of_instance(p8(w(c, 4)));
        const bool pushed = level_push(level);
        engine::ObjClass* c22 = engine::class_by_type(22);
        u8* s = shield_alloc2(p8(c22->vt->slot_48(c22)));
        // (the PS3 writes the base table 0x512cc8 first and then this one)
        w(s, 0) = addr_of(&kShieldVt2);
        w(s, 4) = 0u;
        f(s, 8) = 0.0f;
        w(s, 0xc) = 0xffffffffu;
        for (u32 i = 0; i < 32; ++i) {
            u8* x = piece_at(s, i);
            w(x, 0) = addr_of(&kPieceVt2);
            w(x, 4) = 0u;
            f(x, 8) = 0.0f;
            w(x, 0xc) = 0xffffffffu;
        }
        u8* l = s + 0x127c;
        w(l, 0) = addr_of(&kListenerVt2);
        w(l, 0xc) = 0xffffffffu;
        f(l, 8) = 0.0f;
        w(l, 4) = 0u;
        u8* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
        u8* head = S();
        w(n, 4) = 0u;
        w(n, 8) = addr_of(s);
        const u32 last = w(head, 4);
        w(n, 0) = addr_of(head);
        w(head, 4) = addr_of(n);
        w(n, 4) = last;
        w(p8(last), 0) = addr_of(n);
        w(s, 0x129c) = 0u;
        if (shield_setup2(s, w(o, 0x64))) {
            engine::ObjHdr* hh = c4_handle_create2(0x1000, reinterpret_cast<void*>(shield_handle_frame2));
            u8* hp = reinterpret_cast<u8*>(hh);
            w(s, 0x129c) = addr_of(hp);
            at<bfn<void(u8*)>>(hp, 0x48) = shield_handle_release2;
            hp = p8(w(s, 0x129c));
            w(hp, 0x64) = u32(w(o, 0x64));
            w(p8(w(s, 0x129c)), 0x50) = addr_of(s);
            at<be<u16>>(p8(w(s, 0x129c)), 0x2c) = 0x4000;
            obj_activate(p8(w(s, 0x129c)));
        }
        if (!w(s, 0x129c)) engine::vcall<void>(s, 5);
        if (pushed) level_pop();
        end();
        return;
    }
    if (!c) {   // (the PS3 reads through a missing creature)
        end();
        return;
    }
    u8* L = p8(w(c, 0x1c8));
    if (!L) {
        end();
        return;
    }
    if (engine::vcall<s32>(L, 0) == 0) {
        if (engine::vcall<s32>(L, 1) != 0) {
            if (cmd == 0x1b) {
                w(L, 4) = u32(w(L, 4)) | 0x200u;
                f(L, 0x80) = f32(f(rec, 0x10));
            } else if (cmd == 0x1c) {
                w(L, 4) = u32(w(L, 4)) | 0x2000u;
            }
        }
        end();
        return;
    }
    u8* s = L;
    const s32 arg = sb(rec, 0x15);
    auto offset = [&](f32& ox, f32& oy, f32& oz) {
        ox = half(h16(rec, 0x16)) * 16.0f;
        oy = half(h16(rec, 0x18)) * 16.0f;
        oz = half(h16(rec, 0x1a)) * 16.0f;
    };
    // a creature or handle's new home (commands 23..25)
    auto rehome = [&](u8* to) {
        if (!to) return;
        if (const u32 tl = w(to, 0x1c8)) {
            if (engine::vcall<s32>(p8(tl), 0)) return;
        }
        shield_rehome2(s, c, to);
        w(o, 0x64) = ring_first_plain(p8(w(to, 4)));
    };
    switch (cmd) {
    case 1:
        engine::vcall<void>(s, 6);
        break;
    case 2:
        w(s, 4) = u32(w(s, 4)) | 1u;
        break;
    case 3:
        w(s, 4) = u32(w(s, 4)) & ~1u;
        break;
    case 4:
        w(s, 0x1294) = u32(arg);
        if (w(s, 0x1270)) w(s, 0xc) = u32(arg);
        break;
    case 5:
        w(s, 0x1264) = u32(arg) > 0x20 ? 0x20u : u32(arg);
        break;
    case 6: {
        const f32 step = 402.123871f / f32(u64(u32(arg)));
        for (s32 n = arg; n != 0;) {
            s32 ok = shield_piece_take2(s, &w(s, 0x1270));
            if (ok) {
                ok = shield_piece_start2(p8(w(s, 0x1270)), s, step * f32(u64(u32(n))), tgt_of(s));
                if (!ok) {
                    shield_piece_drop2(s, p8(w(s, 0x1270)));
                } else {
                    u8* x = p8(w(s, 0x1270));
                    shield_piece_show2(x, w(x, 0x50) ? s32((u32(w(s, 4)) >> 3) & 1) : 0);
                }
            }
            --n;
            if (n == 0 || !ok) break;
        }
        break;
    }
    case 7:
    case 8: {
        f32 ox, oy, oz;
        offset(ox, oy, oz);
        {
            alignas(16) be<f32> unused[4];
            creature_point(c, unused);   // (the PS3 asks for the point and never reads it)
        }
        alignas(16) u8 loc[0x28] = {};   // (the PS3's target here is stack the call never fills but its handle)
        w(loc, 0x14) = 0xffffffffu;
        for (s32 n = arg; n != 0;) {
            s32 ok = shield_piece_take2(s, &w(s, 0x1274));
            if (ok) {
                u8* x = p8(w(s, 0x1274));
                bool done = false;
                if (cmd == 7) {
                    be<u32>* hh = &w(loc, 0x10);
                    if (shield_find_target2(s, c, hh)) {
                        ok = shield_piece_start2(x, s, 0.0f, loc);
                        if (!ok) {
                            shield_piece_drop2(s, x);
                        } else {
                            shield_piece_send2(s, x, w(loc, 0x10));
                            Vec4 v;
                            shield_point_of2(w(loc, 0x10), s32(w(loc, 0x14)), &v);
                            set_vec(loc, 0, v);
                            shield_piece_place2(x, v);
                            shield_piece_show2(x, s32(u32(w(s, 4)) & 0x10));
                        }
                        done = true;
                    }
                }
                if (!done) {
                    ok = shield_piece_start2(x, s, 0.0f, tgt_of(s));
                    if (!ok) {
                        shield_piece_drop2(s, x);
                    } else {
                        u8* t = tgt_of(s);
                        set_vec(x, 0x40, vec_at(t, 0));
                        const u32 h = w(t, 0x10), j = w(t, 0x14);
                        if (u32(w(x, 0x50)) != h || u32(w(x, 0x54)) != j) {
                            w(x, 4) = u32(w(x, 4)) & ~0x800u;
                            w(x, 0x50) = h;
                            w(x, 0x54) = j;
                        }
                        Vec4 v;
                        if (shield_point_of2(h, s32(j), &v)) set_vec(x, 0x40, v);
                        f32 r = f(t, 0x18);
                        if (!(r > 1.6f)) r = 1.6f;
                        f(x, 0x58) = r;
                        f(x, 0x5c) = f32(f(t, 0x1c));
                        f(x, 0x60) = rand_range(f(t, 0x20), f(t, 0x24));
                        Vec4 p;
                        shield_ring_point2(&p, ox, oy, dfv(shield_of(x), 0x88) * 16.0f, vec_at(x, 0x40));
                        shield_piece_place2(x, p);
                        shield_piece_scatter2(s, x, ox, oy, 1);
                    }
                }
            }
            --n;
            if (n == 0 || !ok) break;
        }
        break;
    }
    case 9:
        for (s32 n = arg; n != 0;) {
            u32 x = w(s, 0x1274);
            if (!x) x = w(s, 0x1270);
            if (!x) break;
            --n;
            shield_piece_drop2(s, p8(x));
        }
        break;
    case 10: {
        const f32 r = f32(f(rec, 0x10)) * 16.0f;
        s32 n = arg;
        if (n == 0) break;
        for (u32 k = w(s, 0x1274); k && n; k = w(p8(k), 0x68)) {
            --n;
            shield_piece_lift2(s, p8(k), r);
        }
        while (n && w(s, 0x1270)) {
            shield_piece_launch2(s);
            --n;
            shield_piece_lift2(s, p8(w(s, 0x1274)), r);
        }
        break;
    }
    case 11:
        for (s32 n = arg; n && w(s, 0x1270);) {
            shield_piece_launch2(s);
            --n;
            shield_piece_scatter2(s, p8(w(s, 0x1274)), dfv(s, 0x3c) * 16.0f, dfv(s, 0x40) * 16.0f, 1);
        }
        break;
    case 12:
        for (s32 n = arg; n && w(s, 0x1270);) {
            --n;
            shield_send_one2(s, c);
        }
        break;
    case 13:
        for (s32 n = arg; n && w(s, 0x1274);) {
            --n;
            shield_piece_recall2(s, p8(w(s, 0x1274)));
        }
        break;
    case 16:
        w(s, 0x12a0) = addr_of(s + 0x1210);
        for (u32 k = w(s, 0x1274); k; k = w(p8(k), 0x68))
            shield_piece_scatter2(s, p8(k), dfv(s, 0x3c) * 16.0f, dfv(s, 0x40) * 16.0f, 1);
        break;
    case 17:
        w(s, 4) = u32(w(s, 4)) | 2u;
        f(s, 0x12a4) = f32(f(rec, 0x10)) * 16.0f;
        [[fallthrough]];
    case 14:
    case 15: {
        const bool throw_round = (u32(w(s, 4)) & 2) && cmd == 0x11;
        f32 ox, oy, oz, ow;
        offset(ox, oy, oz);
        if (throw_round) {
            u8* t = tgt_of(s);
            ox += f32(f(t, 0));
            oy += f32(f(t, 4));
            oz += f32(f(t, 8));
            ow = f32(f(t, 0xc)) + 0.0f;
        } else {
            f(s, 0x1250) = f32(f(rec, 0x10)) * 16.0f;
            u8* d = def_of(s);
            f(s, 0x1254) = f32(f(d, 0x68));
            f(s, 0x125c) = f32(f(d, 0x7c));
            f(s, 0x1258) = rand_range(f(d, 0x78), f(d, 0x7c));
            Vec4 base;
            if (cmd == 0xf) {
                const u32 h = ring_first_plain(p8(w(c, 4)));
                w(s, 0x1248) = h;
                const s32 j = model_find_joint2(ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc))), w(rec, 0x1c));
                w(s, 0x124c) = u32(j);
                shield_point_of2(h, j, &base);
            } else {
                w(s, 0x1248) = 0u;
                w(s, 0x124c) = 0xffffffffu;
                alignas(16) be<f32> v[4];
                creature_point(c, v);
                base = Vec4{v[0], v[1], v[2], v[3]};
            }
            ox += f32(base.x);
            oy += f32(base.y);
            oz += f32(base.z);
            ow = f32(base.w) + 0.0f;
            set_vec(s, 0x1238, ox, oy, oz, ow);
            w(s, 0x12a0) = addr_of(s + 0x1238);
        }
        s32 n = arg;
        if (n == 0) break;
        for (u32 pass = 0; pass <= 1; ++pass) {
            for (u32 k = w(s, 0x1274); k;) {
                u8* x = p8(k);
                if (!throw_round) {
                    w(x, 4) = (u32(w(x, 4)) | 1u) & ~0x802u;
                    u8* t = tgt_of(s);
                    set_vec(x, 0x40, vec_at(t, 0));
                    const u32 h = w(t, 0x10), j = w(t, 0x14);
                    if (u32(w(x, 0x50)) != h || u32(w(x, 0x54)) != j) {
                        w(x, 4) = u32(w(x, 4)) & ~0x800u;
                        w(x, 0x50) = h;
                        w(x, 0x54) = j;
                    }
                    Vec4 v;
                    if (shield_point_of2(h, s32(j), &v)) set_vec(x, 0x40, v);
                    f32 r = f(t, 0x18);
                    if (!(r > 1.6f)) r = 1.6f;
                    f(x, 0x5c) = f32(f(t, 0x1c));
                    f(x, 0x58) = r;
                    f(x, 0x60) = rand_range(f(t, 0x20), f(t, 0x24));
                } else {
                    const f32 tr = f(s, 0x12a4);
                    Vec4 p;
                    shield_ring_point2(&p, tr, tr + tr, dfv(shield_of(x), 0x64) * 16.0f, Vec4{ox, oy, oz, ow});
                    const f32 py = std::fmaf(dfv(shield_of(x), 0x64), -16.0f, f32(p.y));
                    shield_piece_unhold2(x);
                    const f32 sp = f(x, 0x5c);
                    f(x, 0x58) = 1.6f;
                    w(x, 4) = (u32(w(x, 4)) | 4u) & ~0x803u;
                    const f32 lo = sp * 0.75f;
                    f(x, 0x5c) = std::fmaf(engine::rng_next(&engine::g_rng), std::fmaf(sp, 1.25f, -lo), lo);
                    set_vec(x, 0x40, p.x, py, p.z, p.w);
                }
                --n;
                k = w(x, 0x68);
                if (n == 0) goto done;
            }
            if (w(s, 0x1270))
                for (s32 m = n; m != 0; --m) shield_piece_launch2(s);
        }
    done:
        break;
    }
    case 18:
        if (u32(w(s, 4)) & 2) w(s, 4) = u32(w(s, 4)) | 4u;
        break;
    case 19:
    case 20: {
        const bool show = cmd == 0x13;
        if (arg & 1) {
            w(s, 4) = (u32(w(s, 4)) & ~8u) | (show ? 8u : 0u);
            for (u32 k = w(s, 0x1270); k; k = w(p8(k), 0x68))
                shield_piece_show2(p8(k), show ? s32(!(u32(w(p8(k), 4)) & 2)) : 0);
        }
        if (arg & 2) {
            w(s, 4) = (u32(w(s, 4)) & ~0x10u) | (show ? 0x10u : 0u);
            for (u32 k = w(s, 0x1274); k; k = w(p8(k), 0x68))
                shield_piece_show2(p8(k), show ? s32(!(u32(w(p8(k), 4)) & 2)) : 0);
        }
        break;
    }
    case 21:
        for (const u32 off : {0x1270u, 0x1274u}) {
            for (u32 k = w(s, off); k; k = w(p8(k), 0x68)) {
                u8* x = p8(k);
                u32 fl = w(x, 4);
                fl = (fl & ~0x2000u) | ((fl & 0x2800) ? 0x2000u : 0u);
                w(x, 4) = fl | 0x4000u;
            }
        }
        break;
    case 22:
        f(s, 0x126c) = f32(f(rec, 0x10));
        break;
    case 23:
        rehome(handle_actor(w(c, 0x1b8)));
        break;
    case 24:
        rehome(handle_actor(w(c, 0x1b4)));
        break;
    case 25:
        rehome(p8(w(p8(u32(g_00577968)), 4)));
        break;
    case 26:
        w(s, 0x1220) = 0u;
        w(s, 4) = u32(w(s, 4)) | 0x10u;
        w(tgt_of(s), 0x10) = 0u;
        w(c, 0x1c8) = 0u;
        w(o, 0x64) = 0u;
        break;
    default:
        break;
    }
    end();
}

}  // namespace gowc::game
