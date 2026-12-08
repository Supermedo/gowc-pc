// SuperMedo God of War Collection PC - decompiled GOW1: a creature's combat controller (0x208 bytes, pool slots
// of 0x210; the "CombatFile" unit 0xca234-0xd906c): the move playing through the creature's stance, the
// creature's CombatFileSet instance, the objects it holds and the collision handler it gives the creature.
#include <cstdio>
#include <cstdlib>
#include "gow1/game/combat_ctl.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/collision.h"
#include "gow1/game/script_entities.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/engine/name_hash.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"

#include "gow1/game/camera_target.h"

#include <cstring>

extern "C" {
// not decompiled yet
extern gowc::bep<gowc::vfs::TweakTemplate> g_00560a18;   // the CombatFileSet template
extern gowc::bep<void> g_00563984;                 // the default level
}

namespace gowc::game {

u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp

struct CombatCtl {
    be<f32> _00[4];               // 0x00 0
    be<f32> _10[4];               // 0x10 0
    be<f32> _20, _24;             // 0x20 0
    be<u32> _28;                  // 0x28 0
    be<f32> _2c, _30;             // 0x2c 1
    be<f32> _34;                  // 0x34 0
    bep<u8> move_slot;            // 0x38 0
    bep<u8> combat_file;          // 0x3c the creature's CombatFileSet instance
    bep<engine::InstanceDef> held_def;   // 0x40 0
    be<u32> _44;                  // 0x44 0
    bep<u8> creature;             // 0x48 the owner
    be<u32> playing;              // 0x4c set while a move plays
    be<s32> _50;                  // 0x50 -1
    bep<u8> move;                 // 0x54 the move (its +0xc: a half-float speed)
    be<s32> event_id;             // 0x58 -1 (the event the move ends with)
    bep<u8> eval;                 // 0x5c the move's class 3 evaluator
    be<u32> clip;                 // 0x60
    be<f32> _64;                  // 0x64 0
    be<u64> _68, _70;             // 0x68 0
    u8 _78[8];
    be<u32> _80, _84;             // 0x80 0
    engine::ObjLink held;         // 0x88 held objects (12-byte nodes: next, prev, object)
    engine::ObjLink _90;          // 0x90 empty
    be<s32> _98;                  // 0x98 -1
    u8 _9c, _9d, _9e, _9f;        // 0x9c 0
    be<s32> _a0, _a4, _a8;        // 0xa0 -1
    u8 _ac[0x1ac - 0xac];
    be<u32> flags;                // 0x1ac
    be<u32> _1b0;                 // 0x1b0 0
    be<f32> _1b4, _1b8;           // 0x1b4 0
    u8 _1bc[4];
    bep<u8> _1c0;                 // 0x1c0 -> +0x1c8
    u8 _1c4, _1c5, _1c6, _1c7;    // 0x1c4 8, -1, 0, 0
    u8 _1c8[0x208 - 0x1c8];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(CombatCtl, held, 0x88);
GOWC_OFFSET(CombatCtl, flags, 0x1ac);
GOWC_OFFSET(CombatCtl, _1c0, 0x1c0);
#pragma clang diagnostic pop
GOWC_SIZE(CombatCtl, 0x208);

bep<mem::Pool> g_combat_ctl_pool;   // @gow1 00560a14

// @gow1 000ca954  0x210-byte slots, 32 then 8 more at a time, on the permanent level's heap
void combat_ctl_pool_create() {
    if (g_combat_ctl_pool) return;
    u8* level = level_perm_or_innermost();
    g_combat_ctl_pool = mem::pool_create(reinterpret_cast<bep<mem::Heap>*>(level + 0x74)->get(), 0x210, 0x20, 8, 0x10);
}

// @gow1 000ca9c4  (the size argument is not used)
CombatCtl* combat_ctl_alloc(u32) {
    if (!g_combat_ctl_pool) combat_ctl_pool_create();
    return static_cast<CombatCtl*>(mem::pool_alloc(g_combat_ctl_pool.get()));
}

// @gow1 000ca390  the CombatFileSet instance numbered n (made when new)
u8* combat_file_set(s32 n) {
    return reinterpret_cast<u8*>(vfs::template_instance(g_00560a18.get(), u16(n), true));
}

// @gow1 000ca3c8
void combat_ctl_set_file(CombatCtl* c, s32 n) { c->combat_file = combat_file_set(n); }

// @gow1 000c9f40
void combat_ctl_clear_targets(CombatCtl* c) {
    c->_9f = 0;
    c->_a8 = -1;
    c->_a0 = -1;
    c->_a4 = -1;
    c->_9c = 0;
    c->_9d = 0;
    c->_9e = 0;
}

// @gow1 000cb048  every held object let go (its +4 |= 3) and its node freed
void combat_ctl_drop_held(CombatCtl* c) {
    engine::ObjLink* head = &c->held;
    for (engine::ObjLink* l = head->next.get(); l != head;) {
        engine::ObjLink* next = l->next.get();
        u8* obj = *reinterpret_cast<bep<u8>*>(reinterpret_cast<u8*>(l) + 8);
        auto& f = *reinterpret_cast<be<u16>*>(obj + 4);
        f = u16(f | 3);
        engine::ObjLink* prev = l->prev.get();
        prev->next = l->next;
        engine::ObjLink* n = l->next.get();
        l->next = nullptr;
        n->prev = prev;
        l->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12.get(), l);
        l = next;
    }
}

// @gow1 000c97c4  the link of move `move` in one of the combat file's link sets (+8 its data: +2 the count,
// +4 the table's offset; 4-byte entries {link offset, move} sorted by move), null when it has none
const foe::CombatLink* combat_set_link(const u8* set, u16 move) {
    const u8* d = reinterpret_cast<const bep<u8>*>(set + 8)->get();
    const s32 n = u16(*reinterpret_cast<const be<u16>*>(d + 2));
    const u8* e = d + u16(*reinterpret_cast<const be<u16>*>(d + 4)) + 4;
    for (s32 i = 0; i < n; ++i, e += 4) {
        const u16 m = *reinterpret_cast<const be<u16>*>(e + 2);
        if (move == m) return reinterpret_cast<const foe::CombatLink*>(e + u16(*reinterpret_cast<const be<u16>*>(e)));
        if (move < m) return nullptr;
    }
    return nullptr;
}

// @gow1 000c9978  the link of move `move` in the first of the combat file's eight sets (+0x44) that has it
const foe::CombatLink* combat_file_link(const u8* file, u16 move) {
    for (u32 set = 0; set < 8; ++set) {
        const u8* s = reinterpret_cast<const bep<u8>*>(file + 0x44 + 4 * set)->get();
        if (!s) continue;
        if (const foe::CombatLink* l = combat_set_link(s, move)) return l;
    }
    return nullptr;
}

// @gow1 000caa34  while a move plays: whether its events (a table of self-relative u16 offsets at +0xa, count
// byte +0x16) hold a script (kind byte +0xf 8) by the hash of `name`
s32 combat_move_has_script(CombatCtl* c, const char* name) {
    if (u32(c->playing) == 0) return 0;
    const u8* mv = c->move.get();
    const u32 hash = engine::name_hash(name, 0);
    const u8* slot = mv + u32(*reinterpret_cast<const be<u16>*>(mv + 0xa));
    const u32 n = mv[0x16];
    for (u32 i = 0; i < n; ++i, slot += 4) {
        const u8* e = slot + u32(*reinterpret_cast<const be<u16>*>(slot));
        if (e[0xf] == 8 && u32(*reinterpret_cast<const be<u32>*>(e)) == hash) return 1;
    }
    return 0;
}

// @gow1 000cae14  move `move` (from the combat file's sets) queued to start at once (+0x64 0, the queue
// bytes +0x1c6 0 / +0x1c5 -1); nothing when the file has no such move
void combat_ctl_set_move(CombatCtl* c, s16 move) {
    const foe::CombatLink* l = combat_file_link(c->combat_file.get(), u16(move));
    if (std::getenv("GOWC_HITLOG"))   // TEMP s71: moves set by key (messages, AI)
        std::fprintf(stderr, "s71key creature %08x key %d link %d\n", u32(*reinterpret_cast<be<u32>*>(c->creature.get() + 4)),
                     s32(move), l ? s32(l->move) : -99);
    if (!l) return;
    c->_64 = 0.0f;
    c->_1c6 = 0;
    c->_1c5 = 0xff;
    foe::combat_queue_link(reinterpret_cast<foe::CombatCtl*>(c), l, 1.0f);
}

// @gow1 000ccc44  the move stopped: a move that has run to its end posts its end event; held objects let
// go, the held definition released; a looping move (flags 0x108) is played once more through the stance
// (its result dropped); the flags keep 0x4004 plus the combat file's
void combat_ctl_stop(CombatCtl* c) {
    if (c->playing) {
        u8* e = c->eval;
        const f32 t = *reinterpret_cast<be<f32>*>(e + 0xc);
        const f32 dt = engine::class3_eval_dt(e);
        u8* clip = *reinterpret_cast<bep<u8>*>(c->eval.get() + 0x3c);
        const f32 len = clip ? f32(*reinterpret_cast<be<f32>*>(clip + 0x1c)) : 0.0f;
        const f32 at = (t + dt) / len;
        if (at > 0.0f && at >= 1.0f)
            script_event_post(0x417, u32(s32(c->event_id)), 0, 0, ptr<engine::Instance>(u32(*reinterpret_cast<be<u32>*>(c->creature.get() + 4))));
    }
    combat_ctl_drop_held(c);
    if (c->held_def) {
        engine::instance_def_release(c->held_def.get());
        cam_focus_set(&g_cam_focus, nullptr);
        c->held_def = nullptr;
    }
    c->_44 = 0;
    u8* creature = c->creature;
    u8* stance = engine::vcall<u8*>(creature, 11);   // the creature's slot 0x2c: its stance
    if (c->eval && (u32(*reinterpret_cast<be<u32>*>(c->eval.get() + 0x30)) & 0x108) != 0) {
        // the move's +0xc half float as a speed
        const u32 h = *reinterpret_cast<be<u16>*>(c->move.get() + 0xc);
        const u32 bits = ((h & 0x8000) << 16) | ((h & 0x7fff) << 13);
        f32 v, scale;
        const u32 k = 0x07800000u;
        std::memcpy(&v, &bits, 4);
        std::memcpy(&scale, &k, 4);
        c->eval = stance_play_clip(v / scale, 0.0f, stance, c->clip);
    }
    c->eval = nullptr;
    c->event_id = -1;
    c->playing = 0;
    c->move = nullptr;
    *reinterpret_cast<be<u32>*>(stance + 0xa8) = 0;
    const u32 keep = u32(c->flags) & 0x4004;
    c->flags = keep;
    const u32 file = c->combat_file ? u32(*reinterpret_cast<be<u32>*>(c->combat_file.get() + 0x30)) : 0;
    c->flags = file | keep;
    c->_1b0 = 0;
}

// @gow1 000ccf50  stopped and every value back to its start
void combat_ctl_reset(CombatCtl* c) {
    combat_ctl_stop(c);
    c->_1c6 = 0;
    c->_1c5 = 0xff;
    c->_28 = 0;
    c->_1b8 = 0.0f;
    c->_20 = 0.0f;
    c->_24 = 0.0f;
    c->_34 = 0.0f;
    c->_64 = 0.0f;
    c->_1b4 = 0.0f;
    c->_2c = 1.0f;
    c->_50 = -1;
    c->_84 = 0;
    c->_98 = -1;
    c->_30 = 1.0f;
    c->_68 = 0;
    c->_70 = 0;
    c->_80 = 0;
    combat_ctl_clear_targets(c);
    for (auto& f : c->_10) f = 0.0f;
    for (auto& f : c->_00) f = 0.0f;
}

// @gow1 000cd02c @gow1 000cd114  (two identical copies) for the creature; reset, then the creature's collision handler (0xd2d00) set
void combat_ctl_construct(CombatCtl* c, u8* creature) {
    c->held.next = &c->held;
    c->held.prev = &c->held;
    c->_90.next = &c->_90;
    c->_90.prev = &c->_90;
    c->_1c4 = 8;
    c->_1c5 = 0xff;
    c->_1c6 = 0;
    c->_1c0 = c->_1c8;
    c->_1c7 = 0;
    c->flags = 0;
    c->creature = creature;
    c->combat_file = nullptr;
    c->move_slot = nullptr;
    c->eval = nullptr;
    c->held_def = nullptr;
    c->playing = 0;
    combat_ctl_reset(c);
    engine::CollHandler h{};
    h.flags = 0x100303;
    h.callback = bfn<s32()>::to_addr(foe::combat_collision_report);
    h.object = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(creature + 4)));
    engine::coll_handler_set(g_00563984.get(), &h);
}

}  // namespace gowc::game
