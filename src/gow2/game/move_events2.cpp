// SuperMedo God of War Collection PC - decompiled GOW2: a creature move's events (GOW2's form of GOW1's
// combat_events 0xcfbb4, foe/combat_events.cpp). Every frame a move (game/hit_volume2.cpp) plays, 0xea0ec walks
// the move data's event list: an event whose window (its start..end as half floats, over the move's point 0..1)
// holds the point, whose condition holds and whose level is reached (the hero state's +0x89, or with the player's
// item flags 0x7c00 the per-item byte of +0x94) runs its action (set move / set flags, heal or hurt, sounds, orbs,
// effects, time warp, ...). Events that run once are remembered in the move's mask (+0x38..+0x47) until their window
// is left; GOW2 has no percent roll.
// An event (4-byte aligned, self-relative from the data's table): +0 the action (< 33), +1 flags (1: not while the
// creature's foe objects (slot 14: +4 / +8) are out of reach), +2 the condition (< 7), +3 the level (s8), +4 / +6 the
// window's start / end (half floats), +8.. the action's arguments.
// The move data (+0x6c of the move): +0x18 the event table (self-relative offset in the upper 20 bits, the count in
// the low 12).
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "gow1/engine/object.h"
#include "gow2/engine/wind2.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/frame_registry.h"
#include "gow2/engine/script_types.h"
#include "gow2/game/c4_handle2.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/actor.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow2/game/follow_cam2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;      // the player
extern gowc::bep<void> g_00577518;          // the object handle table (GOW1 0x53a6b4)
extern gowc::u8 g_005775b8[0x3b4];          // the hero state (hero_stats2.cpp): +0x60 / +0x64 / +0x68, +0x88, +0x89, +0x94
extern gowc::be<gowc::u32> g_00577658;      // the player's item flags (0x7c00: the level comes from an item)
extern gowc::be<gowc::u32> g_00576790;      // the game's tweak block (+8 a self-relative table, +0x94 the reach, +0xd4)
extern gowc::u8 g_00575300[0x14];           // byte 0: a minigame runs
extern gowc::u8 g_0058bad0[0x64];           // tMove: +0x3c the time warp's timer, +0x40 its rate; +0x48.. two cached hashes
extern gowc::be<gowc::u32> g_005761f4;      // the game object (game_init.cpp)
extern gowc::game::FollowVols2 g_follow_vols2;   // 0x576c6c (follow_cam2.cpp): +0 the follow camera

// not decompiled yet (GOW2)
}
namespace gowc::game { void player_combo_reward2(gowc::u8* p, gowc::u8* reward); }   // 0x8fc8c (hero_stats2.cpp)
namespace gowc::render { void fade_start2(const gowc::u8* rec); }   // 0x267c0c (screen_fade2.cpp)
extern "C" {
}
namespace gowc::game { void arrow_event_fire2(gowc::u8* p, gowc::u8* level, gowc::u8* c, gowc::u32 handle); }   // 0xc0148 (arrow_fire_b179.cpp: event 4)
namespace gowc::orb { void orb_emitter_spawn2(gowc::u8* em, gowc::u8* from, gowc::engine::Vec4 at, gowc::engine::Vec4 to, gowc::u32 no_weapon); }   // 0xc5c04 (orb2.cpp)

namespace gowc::engine {
f32 class3_eval_dt2(u8* e);   // 0x2267d0
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
void c26_obj_set_switch2(void* emitter, s32 i, s32 v);   // 0x2a368c (c26_server2.cpp)
}
namespace gowc::mem { void free_checked(void* p); }   // 0x262bf0
namespace gowc::foe { void actor_add_164(f32 v, engine::Actor* a); }   // 0x6225c (engine/game/actor_fields.cpp)

namespace gowc::game {
void rage_add2(u8* player, f32 v, s32 force);   // 0x8a580 (rage_titans2.cpp)
void magic_spend2(u8* p, f32 v);                // 0x8cc6c (hero_stats2.cpp)
struct LevelScriptObj;
LevelScriptObj* script_instance_handler2(u8* in);
s32 spawn_handler_count_reached2(u8* h);   // 0x1df44 (act_level_obj2.cpp)   // 0x22e18 (script_spawn2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);   // 0x8a4d4 (rage_titans2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);   // 0xeeeac (combat_contact2.cpp)
}  // namespace gowc::game
namespace gowc::game {
extern u32 g_watch_handle2;   // (PC test aid, b186; creature2.cpp)
void rumble_play_effect2(u8* def);   // 0xc9de0 (rumble2.cpp)
void creature_joint_fx_hash2(u8* c, u32 hash, s32 kind);   // 0xba9a8 (creature_fx2.cpp)
void footprint_step2(s32 kind, engine::Vec4 at, engine::Vec4 dir, f32 size, engine::Vec4 up, s32 flip, u8* cr);   // 0x113b4 (blood_pools2.cpp)
void creature_material_sound2(u8* c, s32 kind, s32 second);   // 0xb9c7c (creature_fx2.cpp)
void creature_play_hashed2(u8* c, u32 hash);   // 0x624c0 (rage_titans2.cpp): an actor's sound by hash

u8 hero_item_byte2(u32 item);                                                    // 0x89a50 (hero_stats2.cpp)
u8* screen_obj2();                                                               // 0x11f528 (camera_object2.cpp)
void game_play_sound2(void* gv, s32 slot, const char* sound);                    // 0x320c4 (game_object2.cpp)
s32 model_find_joint2(engine::Model* m, u32 hash);                               // 0x256c6c (creature2.cpp)
void actor_show_marker2(u8* a, u32 on, s32 which);                               // 0x66874 (creature2.cpp)
void actor_effects_stop2(f32 a, f32 b, f32 c, u8* actor, s32 which, u8 flag);    // 0x62934 (creature2.cpp)
u8* actor_effects_start2(f32 a, f32 b, f32 c, u8* actor, s32 which);             // 0x62ae8 (creature2.cpp)
void cam_shake_start2(u8* slot, u32 def);                                         // 0x56784 (follow_cam2.cpp)

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// a self-relative pointer (0: none; 32-bit wrap: offsets may be negative)
u8* rel(u8* at_) {
    const u32 o = *reinterpret_cast<be<u32>*>(at_);
    return o ? ptr<u8>(addr_of(at_) + o) : nullptr;
}
// a self-relative table: the offset in the upper 20 bits (signed), a count in the low 12
u8* rel20(u8* at_) {
    const s32 o = s32(u32(*reinterpret_cast<be<u32>*>(at_)));
    return o ? ptr<u8>(addr_of(at_) + u32(o >> 12)) : nullptr;
}
template <class R = void, class... A>
R vcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}
// a half float as the PS3 widens it (the bits moved up, divided by 2^-112)
f32 half2(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
f32 hf(const u8* e, u32 off) { return half2(*reinterpret_cast<const be<u16>*>(e + off)); }

// the object of handle h (null: a special or stale handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* ent = p8(addr_of(g_00577518.get()) + 8 + (h & 0x1ff) * 12);
    return u32(w(ent, 0)) == h ? p8(w(ent, 8)) : nullptr;
}

// an instance's matrix: its world matrix (brought up to date) when it follows a joint, else its local one
const engine::Mat4& inst_matrix(u8* in) {
    auto* n = reinterpret_cast<engine::WorldNode*>(in);
    if (s16(n->joint) == -1) return n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world;
}

// the length of the clip an eval plays (0: none)
f32 eval_len(u8* e) {
    const u32 c = w(e, 0x3c);
    return c ? f32(f(p8(c), 0x14)) : 0.0f;
}

u8* hero() { return g_005775b8; }

// the event `idx` of a move's data (the table at +0x18)
u8* move_event(u8* table, u32 idx) { return rel(table + idx * 4); }

}  // namespace

// @gow2 00056794  a camera shake `def` (none: nothing) in the camera object's shake slot (+0x1ec)
void cam_shake_at2(u32 cam, u8* def) {
    if (def) cam_shake_start2(p8(cam + 0x1ec), addr_of(def));
}

// @gow2 000d5174  an object (its +0xd4 vector) farther than the reach (the tweak block's +0x94, times 16)
u32 out_of_reach2(u8* o) {
    const f32 r = f32(f(p8(u32(g_00576790)), 0x94)) * 16.0f;
    const f32 x = f(o, 0xd4), y = f(o, 0xd8), z = f(o, 0xdc);
    const f32 d = std::fmaf(z, z, std::fmaf(x, x, y * y));
    return d > r * r ? 1u : 0u;
}

// @gow2 000e3480  (GOW1 combat_holds_event 0xc9a8c) one of the objects the move holds (the ring +0x48; an object's
// +0x6c its event) came from event e
u32 move_holds_event2(u8* m, const u8* e) {
    u8* head = m + 0x48;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0))
        if (u32(w(p8(w(p8(n), 8)), 0x6c)) == addr_of(e)) return 1;
    return 0;
}

// @gow2 000e4f54  the creature tied to the set (its handle +0x4c) when that creature's own set is tied back to the
// first live object of our creature's instance ring (+0xf4); or, untied, when it is the player's creature and our
// creature is the screen object's (null otherwise)
u8* hit_volumes_tied2(u8* hv) {
    u8* other = handle_obj(w(hv, 0x4c));
    if (!other) return nullptr;
    const u32 back = w(p8(w(other, 0x1c0)), 0x4c);
    u32 first = 0;
    if (const u32 ring = w(p8(w(p8(w(hv, 0x30)), 4)), 0xf4)) {
        for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
            const u32 v = w(p8(n), 8);
            if (!(v & 0xe0000000u)) {
                first = v;
                break;
            }
        }
    }
    if (first == back) return other;
    if (!screen_obj2()) return nullptr;
    const u32 pl = g_00577968;
    if (!pl || u32(w(p8(pl), 4)) != addr_of(other)) return nullptr;
    return u32(w(screen_obj2(), 4)) == u32(w(hv, 0x30)) ? other : nullptr;
}

// @gow2 00250558 @gow2 00250d4c  a class-4 definition for an object of the script type `t` (its callbacks copied to +0x24..+0x3f):
// flags 0x1000, the default (empty) name
void c4_def_from_type2(C4HandleDef2* d, const engine::ScriptTypeDesc* t) {
    d->id = 4;
    d->_04 = 0;
    d->_20 = 0x1000;
    d->_22 = 0;
    d->_42 = 0;
    d->_40 = 0;
    char name[0x18] = {};   // (0x4c8f18: empty)
    name[0x17] = 0;
    std::memcpy(d->name, name, 0x18);
    std::memcpy(reinterpret_cast<u8*>(d) + 0x24, t, 0x1c);
    d->_4c = 0;
    d->buf = nullptr;
    d->_48 = 0;
}

// @gow2 000e4c34  (GOW1 combat_event_script 0xcdb2c) a script object of the type named `hash` for event e of the
// move (none of that name: nothing): made with the creature's level set entered and its instance on the instance
// set's construction stack; given (+0x64) the first live handle of the creature's instance ring, the move (+0x68),
// the event (+0x6c), the type's hash (+0x70) and `arg` (+0x74); activated and held by the move (its ring +0x48)
void move_script2(u8* m, u32 hash, u32 arg, const u8* e) {
    auto* type = static_cast<const engine::ScriptTypeDesc*>(engine::find_hashed(hash));
    u8* cr = p8(w(p8(w(m, 0)), 0x30));
    if (static const bool lg = std::getenv("GOWC_SCRLOG") != nullptr; lg)   // (n1 test aid: each move script asked for)
        std::fprintf(stderr, "[scr] %08x arg %08x move %08x%s\n", hash, arg, u32(w(p8(w(m, 0x6c)), 0xc)), type ? "" : " (no such type)");
    if (!type) return;
    engine::ObjClass* c1 = engine::class_by_type(engine::kClassInstance);
    auto* il = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(w(cr, 4)))));
    const u32 owner = w(il, 0x88);
    engine::ObjClass* world = engine::world_class();
    const bool pushed = world->vt->slot_48(world) != owner;
    if (pushed) {
        engine::ObjClass* oc = engine::class_by_type(at<be<u16>>(p8(owner), 6));
        oc->vt->slot_40(oc, ptr<engine::ObjHdr>(owner + 4));
    }
    // the instance on the construction stack (+0xd8 of the instance set, its top at +0x118)
    u8* st = reinterpret_cast<u8*>(engine::class_by_type(engine::kClassInstance)) + 0xd8;
    const s8 top = s8(st[0x40] + 1);
    st[0x40] = u8(top);
    reinterpret_cast<be<u32>*>(st)[top] = w(cr, 4);
    C4HandleDef2 def;
    c4_def_from_type2(&def, type);
    engine::ObjClass* c4 = engine::class_by_type(4);
    engine::ObjHdr* h = c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def));
    u8* ho = reinterpret_cast<u8*>(h);
    w(ho, 0x1c) = 0u;
    if (def.buf) mem::free_checked(def.buf.get());
    st = reinterpret_cast<u8*>(engine::class_by_type(engine::kClassInstance)) + 0xd8;
    st[0x40] = u8(st[0x40] - 1);
    u32 first = 0;
    if (const u32 ring = w(p8(w(cr, 4)), 0xf4)) {
        for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
            const u32 v = w(p8(n), 8);
            if (!(v & 0xe0000000u)) {
                first = v;
                break;
            }
        }
    }
    w(ho, 0x64) = first;
    w(ho, 0x6c) = addr_of(e);
    w(ho, 0x70) = hash;
    w(ho, 0x74) = arg;
    w(ho, 0x68) = addr_of(m);
    engine::ObjClass* hc = engine::obj_class_of(h);
    hc->vt->activate(hc, h);
    if (pushed) world->vt->slot_44(world);
    // held: a node {next, prev, object} at the ring's tail
    u8* nd = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    u8* ring = m + 0x48;
    w(nd, 8) = addr_of(h);
    w(nd, 4) = 0u;
    const u32 tail = w(ring, 4);
    w(nd, 0) = addr_of(ring);
    w(ring, 4) = addr_of(nd);
    w(nd, 4) = tail;
    w(p8(tail), 0) = addr_of(nd);
}

// @gow2 000ea0ec  the move's events at its point (see the file comment). The move: +0 its set, +4 the eval it plays,
// +8 an event (21), +0xc a number (18), +0x10 / +0x14 flags (1, 19, 20), +0x38 the once mask, +0x48 the held objects,
// +0x57 a slot (handles at +0x64 + 12 * slot), +0x58 / +0x5c / +0x60 frame stamps, +0x64 a value (14), +0x6c its
// data, +0x2b0 flags (1; 0x400000 when the tied set wants it), +0x2b4 flags (1 / 2 by 27, 4: untied and +0x2b0 had
// 0x600000). The tied creature's moves (unless its creature's +0x168 has 0x2000) run their events this frame too.
void move_events2(u8* m) {
    u8* ev = p8(w(m, 4));
    f32 t = f32(f(ev, 0xc)) / eval_len(ev);
    if (!(t > 0.0f)) t = 0.0f;
    else if (!(t < 1.0f)) t = 1.0f;

    // held objects whose event window has passed are let go
    u8* head = m + 0x48;
    for (u32 n = w(head, 0); n != addr_of(head);) {
        u8* nd = p8(n);
        n = w(nd, 0);
        u8* obj = p8(w(nd, 8));
        u8* oe = p8(w(obj, 0x6c));
        if (hf(oe, 4) <= t && hf(oe, 6) >= t) continue;
        at<be<u16>>(obj, 4) = u16(at<be<u16>>(obj, 4) | 3);
        const u32 prev = w(nd, 4);
        w(p8(prev), 0) = w(nd, 0);
        const u32 next = w(nd, 0);
        w(nd, 0) = 0u;
        w(p8(next), 4) = prev;
        w(nd, 4) = 0u;
        mem::pool_free(mem::g_heaps.pool_12.get(), nd);
    }

    u8* hv = p8(w(m, 0));
    u8* tied = hit_volumes_tied2(hv);
    const bool keep_flag = !tied && (u32(w(m, 0x2b0)) & 0x600000u) != 0;
    if (static const char* ml = std::getenv("GOWC_MEVLOG"); ml && std::strtoul(ml, nullptr, 16) == u32(w(p8(w(m, 0x6c)), 0xc))) {
        // (PC test aid, b185: the tie at each frame of the logged move: the handle +0x4c, its object, that object's
        // own set's +0x4c and our instance ring's first live handle; b186: our instance and the clip's length)
        u8* o = handle_obj(w(hv, 0x4c));
        if (u32(g_00577968) && u32(w(hv, 0x30)) == u32(w(p8(u32(g_00577968)), 4)) && !(u32(w(hv, 0x4c)) & 0xe0000000u)) g_watch_handle2 = u32(w(hv, 0x4c));
        std::fprintf(stderr, "[mevtie] f %u t %.3f h %08x obj %08x back %08x 2b0 %08x tied %d keep %d in %08x len %.2f\n", u32(render::g_video.frame), t,
                     u32(w(hv, 0x4c)), addr_of(o), o ? u32(w(p8(w(o, 0x1c0)), 0x4c)) : 0u, u32(w(m, 0x2b0)), tied ? 1 : 0, keep_flag ? 1 : 0,
                     u32(w(p8(w(hv, 0x30)), 4)), eval_len(ev));
        // (b187: the clock's parts: the step, the eval's rate +0x10, its animation's speed +0x2c, time group +0x2a
        // and time rate, the creature's +0x168 / +0x16c, and whether this move is the set's current one +0xb0)
        u8* an = u32(w(ev, 0x50)) ? p8(w(p8(w(ev, 0x50)), 0x14)) : nullptr;
        std::fprintf(stderr, "[mevclk] in %08x dt %.4f rate %.3f speed %.3f grp %d trate %.4f c168 %08x c16c %08x cur %d ev %08x an %08x\n",
                     u32(w(p8(w(hv, 0x30)), 4)), engine::class3_eval_dt2(ev), f32(f(ev, 0x10)), an ? f32(f(an, 0x2c)) : -1.0f,
                     an ? s32(s16(u16(at<be<u16>>(an, 0x2a)))) : -1,
                     an ? engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(an), s16(u16(at<be<u16>>(an, 0x2a)))) : -1.0f,
                     u32(w(p8(w(hv, 0x30)), 0x168)), u32(w(p8(w(hv, 0x30)), 0x16c)), u32(w(hv, 0xb0)) == addr_of(m) ? 1 : 0,
                     addr_of(ev), addr_of(an));
        if (an) {   // (b187: the player's state +4 and flags +0x28, the eval's flags +0x30, its followers +0x48 ring)
            std::fprintf(stderr, "[mevanim] in %08x an %08x st %04x fl28 %04x ev30 %08x evt %.3f follow", u32(w(p8(w(hv, 0x30)), 4)), addr_of(an),
                         u32(u16(at<be<u16>>(an, 4))), u32(u16(at<be<u16>>(an, 0x28))), u32(w(ev, 0x30)), f32(f(ev, 0xc)));
            u8* fh = ev + 0x48;
            u32 k = 0;
            for (u32 n = w(fh, 0); n && n != addr_of(fh) && k < 4; n = w(p8(n), 0), ++k)
                std::fprintf(stderr, " %08x", u32(w(p8(w(p8(n), 8)), 0x60)));
            std::fprintf(stderr, "\n");
        }
        static u32 dumped[8];
        const u32 dk = u32(w(m, 0x6c));
        bool seen = false;
        for (u32 k = 0; k < 8; ++k) seen |= dumped[k] == dk;
        for (u32 k = 0; k < 8 && !seen; ++k) {
            if (dumped[k]) continue;
            dumped[k] = dk;
            u8* dd = p8(dk);
            const u32 cnt = u32(w(dd, 0x18)) & 0xfff;
            for (u32 i = 0; i < cnt; ++i) {   // (b187: every event of this copy of the move, once)
                u8* e = move_event(rel20(dd + 0x18), i);
                std::fprintf(stderr, "[mevdump] in %08x data %08x ev %u act %u fl %02x cond %u lvl %d win %.3f-%.3f args %08x %08x\n",
                             u32(w(p8(w(hv, 0x30)), 4)), dk, i, e[0], e[1], e[2], s32(s8(e[3])), f32(hf(e, 4)), f32(hf(e, 6)),
                             u32(w(e, 8)), u32(w(e, 0xc)));
            }
            break;
        }
    }
    w(m, 0x2b4) = u32(w(m, 0x2b4)) & ~1u;
    w(m, 8) = 0u;
    w(m, 0x64) = 0u;
    w(m, 0x2b0) = 0u;
    w(m, 0xc) = 0u;
    w(m, 0x10) = 0u;
    w(m, 0x14) = 0u;
    u8* data = p8(w(m, 0x6c));
    const u32 count = u32(w(data, 0x18)) & 0xfff;
    u8* table = rel20(data + 0x18);
    const u32 pl_addr = g_00577968;
    u8* pl = pl_addr ? p8(pl_addr) : nullptr;
    u8* cr = p8(w(hv, 0x30));
    u8* h = hero();

    for (u32 i = 0; i < count; ++i) {
        u8* e = move_event(table, i);
        u8& mask = m[0x38 + (i >> 3)];
        const u8 bit = u8(1u << (i & 7));
        if (!(hf(e, 4) <= t) || !(hf(e, 6) >= t)) {
            mask = u8(mask & ~bit);
            continue;
        }
        if (mask & bit) continue;
        auto rearm = [&] { mask = u8(mask & ~bit); };
        const u32 frame = u32(render::g_video.frame);   // (0x822664)

        // the condition
        bool once = false;
        switch (e[2]) {
        case 0:
            once = true;
            break;
        case 1:   // the stamp +0x5c was last frame
            if (u32(w(m, 0x5c)) + 1 != frame) continue;
            break;
        case 2:   // the same, once
            if (u32(w(m, 0x5c)) + 1 != frame) continue;
            once = true;
            break;
        case 3:   // the stamp +0x58 was last frame
            if (u32(w(m, 0x58)) + 1 != frame) continue;
            break;
        case 4: { // +0x5c last frame and the handle of slot +0x57 names the player's creature
            if (u32(w(m, 0x5c)) + 1 != frame) continue;
            const u32 slot_h = w(m, u32(s32(s8(m[0x57])) * 12 + 0x64));
            const u8* o = handle_obj(slot_h);
            if (!pl || u32(w(pl, 4)) != addr_of(o)) continue;
            break;
        }
        case 5:   // the stamp +0x60 was last frame
            if (u32(w(m, 0x60)) + 1 != frame) continue;
            break;
        case 6:   // the creature's +0x170 is used up (once)
            if (f32(f(cr, 0x170)) > 0.0f) continue;
            once = true;
            break;
        default:
            break;
        }
        if (once) mask = u8(mask | bit);

        // the level: the hero state's +0x89, or the item byte of +0x94 when the player has item flags 0x7c00
        s32 level = h[0x89];
        if (pl && (u32(g_00577658) & 0x7c00u)) level = hero_item_byte2(h[0x94]);
        if (s32(s8(e[3])) > level) continue;

        // flag 1: not while one of the creature's foe objects (slot 14: +4, +8; kind +4 -> +0x20 1) is out of reach
        if (e[1] & 1) {
            if (u8* foe = vcall<u8*>(cr, 14)) {
                bool far = false;
                for (u32 k : {4u, 8u}) {
                    const u32 o = w(foe, k);
                    if (!o) continue;
                    if (p8(w(p8(o), 4))[0x20] == 1 && out_of_reach2(p8(o))) {
                        far = true;
                        break;
                    }
                }
                if (far) continue;
            }
        }
        if (e[0] > 0x20) continue;
        if (static const char* ml = std::getenv("GOWC_MEVLOG"); ml && std::strtoul(ml, nullptr, 16) == u32(w(data, 0xc)))   // (PC test aid, b185)
            std::fprintf(stderr, "[mev] %08x ev %u act %u cond %u win %.2f-%.2f t %.3f args %08x %08x cr %08x\n", u32(w(data, 0xc)), i, e[0], e[2],
                         f32(hf(e, 4)), f32(hf(e, 6)), t, u32(w(e, 8)), u32(w(e, 0xc)), addr_of(cr));

        switch (e[0]) {
        case 0:
            break;
        case 1: {   // move flags: +0x2b0 |= the word; 0x02000000 / 0x04000000 -> +0x10 bits 1 / 2, 0x400 -> +0x14 bit 1
            w(m, 0x2b0) = u32(w(m, 0x2b0)) | u32(w(e, 8));
            rearm();
            const u32 v = w(e, 8);
            if (v & 0x02000000u) w(m, 0x10) = u32(w(m, 0x10)) | 1u;
            if (v & 0x04000000u) w(m, 0x10) = u32(w(m, 0x10)) | 2u;
            if (v & 0x400u) w(m, 0x14) = u32(w(m, 0x14)) | 1u;
            break;
        }
        case 2: {   // an amount (+8) given to: 0 the creature, 1 the player's health, 2 its magic, 3 its rage (+0xc)
            f32 v = f(e, 8);
            const u8 kind = e[0xc];
            const u8 fl = e[0xd];
            if (fl & 2) {   // relative: less what it has now
                if (kind == 0) v -= f32(f(cr, 0x170));
                else if (kind == 1) { if (pl) v -= f32(f(h, 0x60)); }
                else if (kind == 2) { if (pl) v -= f32(f(h, 0x68)); }
                else if (kind == 3) { if (pl) v -= f32(f(h, 0x64)); }
            }
            if (fl & 1) {   // spread over the window, this frame's share
                const u16 eh = at<be<u16>>(e, 6), sh = at<be<u16>>(e, 4);
                const f32 dt = engine::class3_eval_dt2(ev);
                const f32 len = eval_len(ev);
                rearm();
                const f32 span = len * (half2(eh) - half2(sh));
                v *= dt / span;
            }
            if (kind == 1) {
                if (pl) magic_spend2(pl, -v);
            } else if (kind == 0) {
                if (static const bool hl = std::getenv("GOWC_HITLOG") != nullptr; hl && v <= -999.0f) {   // (b183 test aid)
                    std::fprintf(stderr, "[hit] move %08x (data %08x) event %u of creature %08x: %.0f | ev",
                                 u32(w(p8(w(m, 0x6c)), 0xc)), u32(w(m, 0x6c)), i, addr_of(cr), v);
                    for (u32 b = 0; b < 16; ++b) std::fprintf(stderr, " %02x", e[b]);
                    std::fprintf(stderr, " | frame %u stamps 58 %u 5c %u 60 %u | t %.3f | slots %d:", frame, u32(w(m, 0x58)),
                                 u32(w(m, 0x5c)), u32(w(m, 0x60)), t, int(s8(m[0x57])));
                    for (s32 k = 0; k < s32(s8(m[0x57])) && k < 4; ++k) {
                        const u8* so = handle_obj(w(m, u32(k * 12 + 0x64)));
                        std::fprintf(stderr, " %08x", so ? addr_of(so) : 0u);
                    }
                    std::fprintf(stderr, " player creature %08x\n", pl ? u32(w(pl, 4)) : 0u);
                }
                if (v <= 0.0f)
                    hv_take_hit2(-v, hv, 0, 0, -1, -1, 0, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 0, 0xf);   // (r4: what the PS3 left there; only the listener slot 3 sees it)
                else
                    foe::actor_add_164(v, reinterpret_cast<engine::Actor*>(cr));
            } else if (kind == 2) {
                if (pl) rage_add2(pl, v, 0);
            } else if (kind == 3) {
                if (pl) {
                    // clamped to 0 .. the table entry (+8 of the tweak block) of the hero's +0x88
                    u8* tb = rel20(p8(u32(g_00576790)) + 8);
                    const f32 top = f32(s16(at<be<u16>>(tb, u32(h[0x88]) * 2)));
                    f32 r = f32(f(h, 0x64)) + v;
                    if (!(r > 0.0f)) r = 0.0f;
                    if (!(r < top)) r = top;
                    f(h, 0x64) = r;
                }
            }
            break;
        }
        case 3: {   // the set's +0x6c (+8 0) or +0x70 (+8 set) from the volume data's value +9 (0..3; else 0.1)
            u8* vd = p8(w(hv, 0x44));
            const u8 k = e[9];
            if (e[8] != 0) {
                f32 v = 0.1f;
                if (k < 4) v = f(vd, 0x4c + k * 4);
                f(hv, 0x70) = v;
                break;
            }
            f32 v = 0.1f;
            if (k < 4) v = f(vd, 0x3c + k * 4);
            f(hv, 0x6c) = v;
            rearm();
            break;
        }
        case 4: {
            u8* p = rel(e + 8);
            if (!p) break;
            engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
            auto* il = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(w(cr, 4)))));
            arrow_event_fire2(p, p8(w(il, 0x88)), cr, w(hv, 0x48));
            break;
        }
        case 5: {   // orbs: from half the creature's height above it (slot 24 the height) to its position
            s32 no_weapon = 0;
            if (u8* hd = reinterpret_cast<u8*>(script_instance_handler2(p8(w(cr, 4))))) no_weapon = spawn_handler_count_reached2(hd);
            u8* p = rel(e + 8);
            if (!p) break;
            u8* in = p8(w(cr, 4));
            const engine::Mat4& a = inst_matrix(in);
            f32 px = a.m[12], py = a.m[13], pz = a.m[14], pw = a.m[15];
            const f32 ht = vcall<f32>(cr, 24);
            const f32 zero = ht * 0.0f;
            const engine::Vec4 from{px + zero, std::fmaf(ht, 8.0f, py), pz + zero, pw + zero};
            const engine::Mat4& b = inst_matrix(p8(w(cr, 4)));
            const engine::Vec4 to{b.m[12], b.m[13], b.m[14], b.m[15]};
            gowc::orb::orb_emitter_spawn2(p, in, from, to, no_weapon);
            break;
        }
        case 6: {   // the creature's +0x1b0 -> +0x10 (when its template's kind is 1 or 5)
            u8* p = rel(e + 8);
            if (!p) break;
            u8* tk = rel(p8(w(cr, 8)) + 4);   // (the PS3 reads address 0 when there is none)
            if (!tk) break;
            if (tk[0] == 1 || tk[0] == 5) w(p8(w(cr, 0x1b0)), 0x10) = addr_of(p);
            break;
        }
        case 7: {   // a sound on the creature; the minigame's two are played on the game object
            if (g_00575300[0] != 0 && u32(w(data, 0xc)) == 0x10940e73u) break;
            const u32 hash = w(e, 8);
            auto& bu_done = g_0058bad0[0x60];
            auto& hi_done = g_0058bad0[0x50];
            if (!bu_done) {
                w(g_0058bad0, 0x48) = engine::name_hash("SND_MINIGAME_BUTTON", 0);
                bu_done = 1;
            }
            if (!hi_done) {
                w(g_0058bad0, 0x58) = engine::name_hash("SND_MINIGAME_HIT", 0);
                hi_done = 1;
            }
            if (hash == u32(w(g_0058bad0, 0x48)))
                game_play_sound2(p8(u32(g_005761f4)), 0, "SND_MINIGAME_BUTTON");
            else if (hash == u32(w(g_0058bad0, 0x58)))
                game_play_sound2(p8(u32(g_005761f4)), 0, "SND_MINIGAME_HIT");
            else
                creature_play_hashed2(cr, hash);
            break;
        }
        case 8: {   // a sound on the object of the slot's handle
            const s32 k = s8(m[0x57]);
            if (k <= 0) break;
            if (u8* o = handle_obj(w(m, u32(k * 12 + 0x64)))) creature_play_hashed2(o, w(e, 8));
            break;
        }
        case 9:     // a sound effect (SCR_Sound) unless one from this event is still held
            if (!move_holds_event2(m, e)) move_script2(m, engine::name_hash("SCR_Sound", 0), w(e, 8), e);
            rearm();
            break;
        case 10:
            if (u8* p = rel(e + 8)) cam_shake_at2(u32(g_follow_vols2.state), p);
            break;
        case 11:
            if (u8* p = rel(e + 8)) rumble_play_effect2(p);
            break;
        case 12:    // the time warp: timer (+0xa), rate (+8)
            f(g_0058bad0, 0x3c) = hf(e, 0xa);
            f(g_0058bad0, 0x40) = hf(e, 8);
            break;
        case 13:    // a script object of the type +8 (its data +0xc)
            move_script2(m, w(e, 8), addr_of(rel(e + 0xc)), e);
            break;
        case 14:
            f(m, 0x64) = hf(e, 8);
            rearm();
            break;
        case 15:
            f(hv, 0x38) = hf(e, 8);
            f(hv, 0x3c) = hf(e, 0xa);
            break;
        case 16: {  // at the creature's position, offset (16 units) along its forward (+8), up (+0xa), right (+0xc)
            const engine::Mat4& a = inst_matrix(p8(w(cr, 4)));
            const f32 fx = -f32(a.m[8]), fy = -f32(a.m[9]), fz = -f32(a.m[10]), fw = a.m[11];
            // right = forward x up
            f32 rx = fy * 0.0f - fz, ry = std::fmaf(fz, 0.0f, -(fx * 0.0f)), rz = fx - fy * 0.0f;
            const f32 len = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                rz *= k;
                rx *= k;
                ry *= k;
            }
            const f32 fwd = hf(e, 8), right = hf(e, 0xc), up = hf(e, 0xa);
            const f32 up0 = up * 0.0f;
            const engine::Mat4& b = inst_matrix(p8(w(cr, 4)));
            const f32 px = b.m[12], pz = b.m[14], py = b.m[13];
            be<u32> obj;
            wind_source_add_timed2(1, &obj);
            const f32 oy = std::fmaf(ry, right, std::fmaf(fy, fwd, up));
            const f32 ox = std::fmaf(rx, right, std::fmaf(fx, fwd, up0));
            const f32 oz = std::fmaf(right, rz, std::fmaf(fz, fwd, up0));
            const f32 ow = std::fmaf(right, 0.0f, std::fmaf(-fw, fwd, up0));
            wind_source_set2(s32(u32(obj)), engine::Vec4{px, py, pz, 160.0f},
                        engine::Vec4{ox * 16.0f, oy * 16.0f, oz * 16.0f, ow * 16.0f});
            break;
        }
        case 17:
            if (u8* p = rel(e + 8)) render::fade_start2(p);
            break;
        case 18:
            w(m, 0xc) = u32(s32(s8(e[8])));
            rearm();
            break;
        case 19:
            w(m, 0x10) = u32(w(m, 0x10)) | u32(w(e, 8));
            rearm();
            break;
        case 20:
            w(m, 0x14) = u32(w(m, 0x14)) | u32(w(e, 8));
            rearm();
            break;
        case 21:
            w(m, 8) = addr_of(e);
            rearm();
            break;
        case 22:
            if (pl) player_hits_add2(f32(s16(at<be<u16>>(e, 8))), addr_of(pl), nullptr);
            break;
        case 23:
            if (pl) g_00577658 = u32(g_00577658) | 2u;
            rearm();
            break;
        case 24:
            if (pl) g_00577658 = u32(g_00577658) | 4u;
            rearm();
            break;
        case 25:
            actor_show_marker2(cr, e[8], s8(e[9]));
            break;
        case 26:
            f(cr, 0x28c) = hf(e, 8);
            rearm();
            break;
        case 27:    // +0x2b4 bit 2 once the set's +0x54 reaches the value; until then bit 1 (every frame)
            if (hf(e, 8) <= f32(f(hv, 0x54))) {
                w(m, 0x2b4) = u32(w(m, 0x2b4)) | 2u;
            } else {
                w(m, 0x2b4) = (u32(w(m, 0x2b4)) | 1u) & ~2u;
                rearm();
            }
            break;
        case 28:    // the player's +0x28 (as an integer) at least the tweak block's +0xd4
            if (!pl) break;
            if (s32(f32(f(pl, 0x28))) < s32(s16(at<be<u16>>(p8(u32(g_00576790)), 0xd4)))) break;
            gowc::game::player_combo_reward2(pl, rel(e + 8));
            break;
        case 29: {  // a joint effect (+0xc the joint's name hash, +8 flags: 0xf its kind, 0x300 an effect at the joint)
            u8* in = p8(w(cr, 4));
            const u32 hash = w(e, 0xc);
            const u32 fl = w(e, 8);
            if (u32(w(in, 0xec)) & 0x80000u) {
                s32 kind = -1;
                switch (fl & 0xf) {
                case 1: kind = 0; break;
                case 2: kind = 1; break;
                case 3: kind = 2; break;
                case 4: kind = 3; break;
                default: break;
                }
                creature_joint_fx_hash2(cr, hash, kind);
            }
            const u32 sel = fl & 0x300;
            if (sel != 0x100 && sel != 0x200) break;
            if (!(u32(w(in, 0xec)) & 0x80000u)) break;
            if (w(cr, 0x26c)) break;
            auto* model = ptr<engine::Model>(u32(w(in, 0xfc)));
            const s32 j = model_find_joint2(model, w(e, 0xc));
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            const engine::Mat4 jm = model->world_joints.get()[j];
            const f32 ux = jm.m[4], uy = jm.m[5], uz = jm.m[6], uw = jm.m[7];
            f32 dy = uy + -1.0f, dx = ux + 0.0f, dz = uz + 0.0f;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                dz *= k;
                dy *= k;
                dx *= k;
            }
            footprint_step2(1, engine::Vec4{jm.m[12], jm.m[13], jm.m[14], jm.m[15]},
                            engine::Vec4{dx, dy, dz, uw + 0.0f}, 1.0f, engine::Vec4{ux, uy, uz, uw}, s32(fl & 0x100), cr);
            break;
        }
        case 30: {  // +8 bit 1: a sound (+0xc); bit 2: the creature's +0x1a0 plays one of a list by its speed
            if (e[8] & 1) creature_play_hashed2(cr, w(e, 0xc));
            if (!(e[8] & 2)) break;
            const u32 o = w(cr, 0x1a0);
            if (!o) break;
            const f32 sp = std::sqrt(std::fmaf(f32(f(cr, 0xe8)), f32(f(cr, 0xe8)),
                                               std::fmaf(f32(f(cr, 0xe0)), f32(f(cr, 0xe0)),
                                                         f32(f(cr, 0xe4)) * f32(f(cr, 0xe4)))));
            const s32 n = s32(u32(w(e, 0x14)) & 0xfff);
            u8* list = rel20(e + 0x14);
            if (!list) break;   // (the PS3 reads near address 0)
            s32 idx = s32(sp / (f32(f(cr, 0x15c)) * 16.0f) * f32(n));
            if (idx > n - 1) idx = n - 1;
            engine::c26_obj_set_switch2(p8(o), s32(u32(w(e, 0x10))), s32(u32(w(list, u32(idx) * 4))));
            break;
        }
        case 31: {
            s32 a = -1, b = 0;
            switch (e[8]) {
            case 0: a = 4; break;
            case 1: a = 5; break;
            case 2: a = 6; break;
            case 3: a = 0; b = 1; break;
            default: break;
            }
            if (u32(w(p8(w(cr, 4)), 0xec)) & 0x80000u) creature_material_sound2(cr, a, b);
            break;
        }
        case 32: {  // the creature's effect +0x14 (1-based; 0: all) started (+0x15 set) or stopped, over +8 (< 0:
                    // the window's length)
            f32 a = f(e, 8);
            if (a < 0.0f) {
                const f32 len = eval_len(ev);
                a = len * (hf(e, 6) - hf(e, 4));
            }
            const s32 which = s32(s8(e[0x14])) - 1;
            if (e[0x15] == 0) actor_effects_stop2(a, f(e, 0xc), f(e, 0x10), cr, which, 1);
            else actor_effects_start2(a, f(e, 0xc), f(e, 0x10), cr, which);
            break;
        }
        }
    }

    if (!tied) {
        if (keep_flag) w(m, 0x2b4) = u32(w(m, 0x2b4)) | 4u;
    } else {
        u8* thv = p8(w(tied, 0x1c0));
        u8* th = thv + 0xa8;
        if (!(u32(w(p8(w(thv, 0x30)), 0x168)) & 0x2000)) {
            for (u32 n = w(th, 0); n != addr_of(th); n = w(p8(n), 0)) {
                u8* v = p8(w(p8(n), 8));
                const u32 frame = u32(render::g_video.frame);   // (0x822664)
                if (u32(w(v, 0x50)) != frame) {
                    w(v, 0x50) = frame;
                    move_events2(v);
                }
            }
        }
        u32 any = u32(w(p8(w(thv, 0x44)), 0x5c)) & 0x200000u;
        for (u32 n = w(th, 0); n != addr_of(th); n = w(p8(n), 0)) any |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & 0x200000u;
        if (any) w(m, 0x2b0) = u32(w(m, 0x2b0)) | 0x400000u;
    }
    if (f32(f(m, 0x64)) == 0.0f) f(p8(w(m, 0)), 0x50) = 0.0f;
}

}  // namespace gowc::game
