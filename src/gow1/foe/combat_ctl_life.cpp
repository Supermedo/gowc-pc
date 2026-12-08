// SuperMedo God of War Collection PC - decompiled GOW1: the combat controller's leftovers of the "CombatFile"
// unit 0xca234-0xd906c (layout in foe/combat_ctl.h): the controller's pool free and destructor, the
// script commands a move waits on (the ring at +0x90), a playing move's damage for a shape kind, and the frees
// of the CombatFileSet / CombatFile instances (pools at 0x560a10 / 0x560a0c).
//
// The +0x90 ring holds 12-byte nodes {next, prev, command} from the 12-byte pool (0x699504): script commands
// (class 4 objects; their +0x64 is their template data) that run on this creature while its move plays
// (SCR_RegenHealthBar, SCR_BMI_NoDodge, SCR_GlowEnemyMeter, SCR_PlayEffect, the berserk blade, ...). A command
// adds itself when it starts and removes itself when it ends; combat_cmd_find_like tells it whether another
// command of the same kind still runs (so the shared effect is only turned off by the last one).
#include <thread>

#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/collision.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/weapon_attachment.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::bep<void> g_00563984;   // the default level (level_sets.cpp)
}

namespace gowc::game {
extern bep<mem::Pool> g_combat_ctl_pool;   // 0x560a14 combat_ctl.cpp
}

namespace gowc::foe {

using engine::C4Obj;
using engine::ObjLink;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// a +0x90 ring node: {next, prev, command}
struct CmdNode {
    bep<CmdNode> next;   // 0x00
    bep<CmdNode> prev;   // 0x04
    bep<C4Obj> cmd;      // 0x08
};
GOWC_SIZE(CmdNode, 0x0c);

CmdNode* ring_head(CombatCtl* c) { return reinterpret_cast<CmdNode*>(&c->_90); }

// every node of a ring back to the 12-byte pool, the ring left empty
void ring_free_all(ObjLink* head) {
    for (ObjLink* l = head->next.get(); l != head;) {
        ObjLink* next = l->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), l);
        l = next;
    }
}

}  // namespace

// @gow1 000ca234  a controller's slot back to the controller pool
void combat_ctl_free(CombatCtl* c) { mem::pool_free(game::g_combat_ctl_pool.get(), c); }

// @gow1 000ca264  a CombatFileSet instance's slot back to its pool (0x560a10)
void combat_file_set_free(void* inst) { mem::pool_free(game::g_weapon_attachments.pool_b.get(), inst); }

// @gow1 000ca294  a CombatFile instance's slot back to its pool (0x560a0c)
void combat_file_free(void* inst) { mem::pool_free(game::g_weapon_attachments.pool_a.get(), inst); }

// @gow1 000ca918  the controller pool destroyed (no callers)
void combat_ctl_pool_destroy() {
    mem::pool_destroy(game::g_combat_ctl_pool.get());
    game::g_combat_ctl_pool = nullptr;
}

// @gow1 000ca324  the command `cmd` added at the end of the controller's command ring
void combat_cmd_add(CombatCtl* c, C4Obj* cmd) {
    auto* n = static_cast<CmdNode*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    CmdNode* head = ring_head(c);
    n->cmd = cmd;
    n->prev = nullptr;
    CmdNode* last = head->prev.get();
    n->next = head;
    head->prev = n;
    n->prev = last;
    last->next = n;
}

// @gow1 000cab14  the damage of the playing move's hit for shape kind `kind` (-1: any kind) whose window holds
// the move's point (0..1), scaled by the controller's damage scale; 0 when no move plays or none matches
f32 combat_move_damage(CombatCtl* c, s32 kind) {
    if (!c->playing) return 0.0f;
    u8* ev = c->eval.get();
    f32 len = 0.0f;
    if (u8* clip = ptr<u8>(u32(fld<be<u32>>(ev, 0x3c)))) len = fld<be<f32>>(clip, 0x1c);
    f32 frac = f32(fld<be<f32>>(ev, 0xc)) / len;
    if (frac <= 0.0f)   // NaN: 1
        frac = 0.0f;
    else if (!(frac < 1.0f))
        frac = 1.0f;
    u8* move = c->move.get();
    const u32 count = fld<u8>(move, 0x15);
    u8* entry = move + u16(fld<be<u16>>(move, 8));
    for (u32 i = 0; i < count; ++i, entry += 4) {
        auto* e = reinterpret_cast<const CombatHitEvent*>(entry + u16(fld<be<u16>>(entry, 0)));
        if (kind != -1 && e->kind != kind) continue;
        if (!(f32(u16(e->start)) / 65535.0f <= frac)) continue;
        if (!(f32(u16(e->end)) / 65535.0f >= frac)) continue;
        return f32(e->damage) * combat_damage_scale(c);
    }
    return 0.0f;
}

// @gow1 000cad28  another command in the ring (not `cmd`) like it: flags 1 the same template data (+0x64),
// 2 the same first data word, 4 the same s16 at data +0xc. Null: none.
// Quirk kept: a command in the ring whose +0x64 is null makes the PS3 loop spin on that node for ever (the
// node is never advanced); the commands always have their data, so it never happens in practice.
C4Obj* combat_cmd_find_like(CombatCtl* c, C4Obj* cmd, u32 flags) {
    u8* mine = ptr<u8>(u32(fld<be<u32>>(cmd, 0x64)));
    CmdNode* head = ring_head(c);
    for (CmdNode* n = head->next.get(); n != head; n = n->next.get()) {
        C4Obj* other = n->cmd.get();
        if (other == cmd) continue;
        u8* data = ptr<u8>(u32(fld<be<u32>>(other, 0x64)));
        while (!data) std::this_thread::yield();   // the PS3 hang (see above)
        bool like = (flags & 1) ? data == mine : true;
        if (flags & 2) like = like && u32(fld<be<u32>>(data, 0)) == u32(fld<be<u32>>(mine, 0));
        if ((flags & 4) && s16(fld<be<s16>>(data, 0xc)) != s16(fld<be<s16>>(mine, 0xc))) continue;
        if (like) return other;
    }
    return nullptr;
}

// @gow1 000caea8  the command `cmd` taken out of the ring (its node freed); nothing when it is not there
void combat_cmd_remove(CombatCtl* c, C4Obj* cmd) {
    CmdNode* head = ring_head(c);
    for (CmdNode* n = head->next.get(); n != head; n = n->next.get()) {
        if (n->cmd.get() != cmd) continue;
        CmdNode* prev = n->prev.get();
        prev->next = n->next;
        CmdNode* next = n->next.get();
        n->next = nullptr;
        next->prev = prev;
        n->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        return;
    }
}

// @gow1 000cd1fc @gow1 000cd334  stopped, the creature's collision handler cleared, the queue's heap buffer
// freed (when it has one), the command ring and the held-object ring emptied
void combat_ctl_destruct(CombatCtl* c) {
    game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(c));
    engine::CollHandler h{};
    h.object = ptr<u8>(u32(fld<be<u32>>(c->creature.get(), 4)));
    engine::coll_handler_set(g_00563984.get(), &h);
    if (c->_1c7 && c->queue) mem::free_checked(c->queue.get());
    ring_free_all(&c->_90);
    c->_90.next = &c->_90;
    c->_90.prev = &c->_90;
    ring_free_all(&c->held);
    c->held.prev = &c->held;
    c->held.next = &c->held;
}

}  // namespace gowc::foe
