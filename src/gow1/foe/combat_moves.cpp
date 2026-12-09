// SuperMedo God of War Collection PC - decompiled GOW1: a creature's combat controller choosing and taking
// hits (the "CombatFile" unit 0xca234-0xd906c, layout in foe/combat_ctl.h). A move is picked from
// the playing move's follow-up links, else from the combat file's eight link sets: every link whose
// conditions hold gets a score (the bits of the conditions it only met by a wildcard), the lowest score wins
// and ties are broken at random. A hit runs the playing move's events first, then lets the creature take it
// (its vtable slot 8), posts script event 0x40f and queues the move the hit kind calls for.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                                 // the object handle table
extern gowc::be<gowc::u32> g_player_obj;                           // the player object (player.cpp)
extern gowc::u8 g_0053aaa4[];                                      // the player's state (+0x7d: the difficulty)
}

namespace gowc::engine {
u8* anim_record_find_group(u8* record, u32 hash);              // 0x13247c anim_swap.h
s32 anim_record_find_anim(u8* record, u32 hash, s32 any_kind);   // 0x1324dc
}

namespace gowc::game {
struct CombatCtl;
void combat_ctl_stop(CombatCtl* c);                  // 0xccc44 combat_ctl.cpp
void combat_ctl_clear_targets(CombatCtl* c);         // 0xc9f40 combat_ctl.cpp
extern bep<mem::Pool> g_ai_instance_pool;            // 0x535144 creature_ai.cpp
struct PlayerStatsState;
extern PlayerStatsState g_player_stats_state;        // 0x53ad70 effects_misc.cpp: the player's move statistics
void player_move_used(PlayerStatsState* s, s16 move);   // 0x71b60 effects_misc.cpp
struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;      // 0x53a710 effects_misc.cpp
extern bep<mem::Pool> g_creature_ai_pool;           // 0x535148 creature_ai.cpp (the creature AI table pool)
}

namespace gowc::foe {

using engine::Actor;
using engine::Vec4;
using engine::vcall;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

u8* handle_entry(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    return u32(fld<be<u32>>(e, 0)) == h ? e : nullptr;
}

u32 player_flags() { return fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 0xc); }
s32 frame_now() { return s32(render::g_video.frame); }

// a wildcard compare: equal, or either side -1 (then `bit` joins the score); false when both are set and differ
bool loose_match(s32 have, s32 want, u32 bit, u32& score) {
    if (have == want) return true;
    if (want != -1 && have != -1) return false;
    score |= bit;
    return true;
}

// the move's point, 0..1 (the move's evaluator time over its clip length)
f32 move_point(CombatCtl* c) {
    u8* ev = c->eval;
    u8* clip = fld<bep<u8>>(ev, 0x3c).get();
    const f32 len = clip ? f32(fld<be<f32>>(clip, 0x1c)) : 0.0f;
    f32 t = f32(fld<be<f32>>(ev, 0xc)) / len;
    if (!(t > 0.0f)) t = 0.0f;
    else if (!(t < 1.0f)) t = 1.0f;
    return t;
}

}  // namespace

// @gow1 000c9c60  the creature's state as the links' flag bits
u32 combat_state_bits(Actor* a) {
    const u32 s = a->state;
    u32 r = (s & 3) ? 2u : 0u;
    if ((s & 0x4c) && !(s & 0x1000)) r |= 4;
    if (s & 0x380) r |= 0x10000;
    if ((s & 0x20) && !(s & 0x400000) && !(s & 0x300000)) r |= 0x20;
    if ((s & 0x400) && (s & 0x20000)) r |= 0x80;
    return r;
}

// @gow1 000cb0f8  link l can be taken now (its score in *score when given): its kind (0x11 / 0x16 also need the
// stamps +0xa4 / +0xa8 to be this frame and the link's bit 0), the state bits, the target, the controller
// flags, the difficulty, the player's flags (pairs of bits: "must be set" / "don't care", else "must be
// clear"), the creature's circle, the playing move's window, the range y, the creature's +0x164 and the
// wildcard fields who / x / a / b / mode
// TEMP s68: why a head-grab link (a 820..840) of the player's creature fails
#define S68FAIL(n) do { static const bool lg_ = std::getenv("GOWC_HITLOG") != nullptr; static u32 s68n_ = 0; \
    if (lg_ && s32(u32(c->creature->state)) < 0 && s32(l->a) >= 820 && s32(l->a) <= 840 && s68n_++ < 6000) \
        std::fprintf(stderr, "s68link f%u move %d a %d la %d kind %d fail %d flags %x lmode %d b %d lb %d y %d\n", \
                     u32(render::g_video.frame), s32(l->move), a, s32(l->a), kind, n, u32(l->flags), s32(l->mode), b, s32(l->b), y); } while (0)
u32 combat_link_matches(CombatCtl* c, const CombatLink* l, u32* score, s32 kind, u32 state, s32 x, s32 a, s32 b,
                        s32 y, s32 who) {
    {   // TEMP s69: every player link to a head-grab move (820..830) or with a 820..840, once
        static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
        static u32 seen[64];
        static u32 nseen = 0;
        if (lg && s32(u32(c->creature->state)) < 0 &&
            ((s32(l->move) >= 820 && s32(l->move) <= 830) || (s32(l->a) >= 820 && s32(l->a) <= 840))) {
            bool old = false;
            for (u32 i = 0; i < nseen; ++i) old = old || seen[i] == addr_of(l);
            if (!old && nseen < 64) {
                seen[nseen++] = addr_of(l);
                std::fprintf(stderr, "s69lnk %08x move %d kind %d flags %x win %u..%u at %u range %d..%d hp %d..%d mode %d a %d b %d who %d 1d %u x %d diff %d\n",
                             addr_of(l), s32(l->move), s32(l->kind), u32(l->flags), u32(l->start), u32(l->end), u32(l->start_at),
                             s32(l->range_lo), s32(l->range_hi), s32(l->health_lo), s32(l->health_hi), s32(l->mode), s32(l->a),
                             s32(l->b), s32(l->who), u32(l->_1d), s32(l->x), s32(l->difficulty));
            }
        }
    }
    u32 f;
    if (kind != -1) {
        const s32 k = l->kind;
        if (k != kind) { S68FAIL(1); return 0; }
        if (k == 0x11 || k == 0x16) {
            if (k == 0x11) {
                if (l->_1d == 4) { S68FAIL(2); return 0; }
                if (s32(c->_a4) != frame_now()) { S68FAIL(3); return 0; }
            } else {
                if (s32(c->_a8) != frame_now()) { S68FAIL(4); return 0; }
            }
            f = l->flags;
            if (!(f & 1)) { S68FAIL(5); return 0; }
        } else {
            f = l->flags;
        }
    } else {
        f = l->flags;
    }
    if (!(f & state)) { S68FAIL(6); return 0; }
    if (f & 0x400) {
        // a live target
        const u32 h = c->target;
        u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
        if (u32(fld<be<u32>>(e, 0)) != h) { S68FAIL(7); return 0; }
        if (u32(fld<be<u32>>(e, 4)) == 0) { S68FAIL(8); return 0; }
    }
    if ((f & 0x800) && !(u32(c->flags) & 0x400)) { S68FAIL(9); return 0; }
    if ((f & 8) && !(u32(c->flags) & 0x1000)) { S68FAIL(10); return 0; }
    if (s32(g_0053aaa4[0x7d]) < s32(l->difficulty)) { S68FAIL(11); return 0; }
    if (!(f & 0x8000)) {
        if (f & 0x2000) {
            if (!(player_flags() & 0x20)) { S68FAIL(12); return 0; }
        } else if (player_flags() & 0x20) {
            { S68FAIL(13); return 0; }
        }
    }
    if (!(f & 0x40000)) {
        if (f & 0x20000) {
            if (!(player_flags() & 8)) { S68FAIL(14); return 0; }
        } else if (player_flags() & 8) {
            { S68FAIL(15); return 0; }
        }
    }
    if (!(f & 0x100000)) {
        if (f & 0x80000) {
            if (!(player_flags() & 0x10)) { S68FAIL(16); return 0; }
        } else if (player_flags() & 0x10) {
            { S68FAIL(17); return 0; }
        }
    }
    if (!(f & 0x200)) {
        if (f & 0x100) {
            if (!(player_flags() & 2)) { S68FAIL(18); return 0; }
        } else if (player_flags() & 2) {
            { S68FAIL(19); return 0; }
        }
    }
    if (!(f & 0x40)) {
        // the mini-game circle: on the creature, or (a player-driven creature) on its target
        Actor* who_a = c->creature;
        bool circle = false;
        if (s32(u32(who_a->state)) < 0) {
            who_a = nullptr;
            if (u8* e = handle_entry(c->target)) who_a = ptr<Actor>(u32(fld<be<u32>>(e, 8)));
        }
        if (who_a) circle = u32(fld<be<u32>>(who_a, 0x1a4)) != 0;
        if (f & 0x10) {
            if (!circle) { S68FAIL(20); return 0; }
        } else if (circle) {
            { S68FAIL(21); return 0; }
        }
    }
    if (c->playing) {
        const f32 t = combat_seen_point(c, move_point(c));   // PC: the point a fixed step would see (issue #6)
        if (f32(u16(l->start)) / 65535.0f > t) { S68FAIL(22); return 0; }
        if (f32(u16(l->end)) / 65535.0f < t) { S68FAIL(23); return 0; }
    }
    if (y != -1) {
        if (s32(l->range_lo) > y) { S68FAIL(24); return 0; }
        if (s32(l->range_hi) < y) { S68FAIL(25); return 0; }
    }
    Actor* cr = c->creature;
    const s32 hp = s32(f32(cr->_164));
    if (s32(l->health_lo) > hp) { S68FAIL(26); return 0; }
    if (s32(l->health_hi) < hp) { S68FAIL(27); return 0; }
    u32 sc = 0;
    if (!loose_match(s32(l->who), who, 1, sc)) { S68FAIL(28); return 0; }
    if (!loose_match(s32(l->x), x, 2, sc)) { S68FAIL(29); return 0; }
    // a: a wildcard; two set values must differ when flag 0x4000 is set, be equal when not
    const s32 la = l->a;
    if (la == a) {
        if (la != -1 && (f & 0x4000)) { S68FAIL(30); return 0; }
    } else if (a == -1 || la == -1) {
        sc |= 4;
    } else if (!(f & 0x4000)) {
        { S68FAIL(31); return 0; }
    }
    if (!loose_match(s32(l->b), b, 8, sc)) { S68FAIL(32); return 0; }
    const s32 mode = s16(vcall<u32>(cr->listener.get(), 3));
    if (!loose_match(s32(l->mode), mode, 0x10, sc)) { S68FAIL(33); return 0; }
    if (score) *score = sc;
    return 1;
}

namespace {

// the links of one table (4-byte entries, the first u16 the link's offset from the entry) scored into the
// candidate list: a lower score restarts it, an equal one joins it
void collect_links(CombatCtl* c, u8* table, u32 count, s32 kind, u32 state, s32 x, s32 a, s32 b, s32 y, s32 who,
                   s32& best, u32& n, const CombatLink** list) {
    for (u32 i = 0; i < count; ++i) {
        u8* entry = table + i * 4;
        auto* l = reinterpret_cast<const CombatLink*>(entry + u16(fld<be<u16>>(entry, 0)));
        u32 score = 0;
        if (!combat_link_matches(c, l, &score, kind, state, x, a, b, y, who)) continue;
        if (s32(score) < best) {
            best = s32(score);
            n = 1;
            list[0] = l;
        } else if (s32(score) == best) {
            list[n++] = l;   // NB no bound (the PS3 list has room for 35)
        }
    }
}

}  // namespace

// @gow1 000cb670  the link to take for `kind` (null: none): the playing move's follow-ups first, else the
// combat file's eight sets
// TEMP s70: dump a combat file once (every set's moves and links, and every move's follow-up links)
void s70_dump_file(CombatCtl* c) {
    static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
    static u32 seen[256];
    static u32 nseen = 0;
    if (!lg || !c->combat_file) return;
    const u32 f = addr_of(c->combat_file.get());
    u32 sig = f;   // the file and its sets' data (a level can rebind them)
    for (u32 k = 0; k < 8; ++k) {
        const u32 s = fld<be<u32>>(c->combat_file.get(), 0x44 + k * 4);
        sig = sig * 31 + s + (s ? u32(fld<be<u32>>(ptr<u8>(s), 8)) * 7 : 0);
    }
    for (u32 i = 0; i < nseen; ++i) if (seen[i] == sig) return;
    if (nseen >= 256) return;
    seen[nseen++] = sig;
    Actor* cr = c->creature;
    const s32 lid = cr->listener ? s16(vcall<u32>(cr->listener.get(), 3)) : -1;
    const bool kr = s32(u32(cr->state)) < 0;
    auto pl = [&](const char* tag, s32 set, s32 mv, const CombatLink* l) {
        std::fprintf(stderr, "s70lnk %08x %s set %d from %d -> move %d kind %d flags %x win %u..%u a %d b %d who %d mode %d x %d hp %d..%d r %d..%d 1d %u 1e %d %d diff %d at %u\n",
                     f, tag, set, mv, s32(l->move), s32(l->kind), u32(l->flags), u32(l->start), u32(l->end), s32(l->a), s32(l->b),
                     s32(l->who), s32(l->mode), s32(l->x), s32(l->health_lo), s32(l->health_hi), s32(l->range_lo), s32(l->range_hi),
                     u32(l->_1d), s32(s8(l->_1e[0])), s32(s8(l->_1e[1])), s32(l->difficulty), u32(l->start_at));
    };
    std::fprintf(stderr, "s70file %08x %s lid %d sig %08x f%u\n", f, kr ? "kratos" : "foe", lid, sig, u32(render::g_video.frame));
    for (u32 k = 0; k < 8; ++k) {
        u8* set = ptr<u8>(u32(fld<be<u32>>(c->combat_file.get(), 0x44 + k * 4)));
        if (!set) continue;
        u8* data = ptr<u8>(u32(fld<be<u32>>(set, 8)));
        const u32 nm = u16(fld<be<u16>>(data, 0));
        const u32 nl = u16(fld<be<u16>>(data, 2));
        std::fprintf(stderr, "s70set %08x set %d set@%08x moves %u links %u\n", f, k, addr_of(set), nm, nl);
        u8* lt = data + u16(fld<be<u16>>(data, 4)) + 4;
        for (u32 i = 0; i < nl; ++i) {
            u8* e = lt + i * 4;
            pl("pad", s32(k), s32(u16(fld<be<u16>>(e, 2))), reinterpret_cast<const CombatLink*>(e + u16(fld<be<u16>>(e, 0))));
        }
        for (u32 m = 0; m < nm; ++m) {
            u8* mv = data + 8 + m * 0x18;
            const s32 id = u16(fld<be<u16>>(mv, 4));
            const u32 cnt = mv[0x14];
            std::fprintf(stderr, "s70move %08x set %d move %d links %u hits %u events %u\n", f, k, id, cnt, u32(mv[0x15]), u32(mv[0x16]));
            u8* t = mv + u16(fld<be<u16>>(mv, 6));
            for (u32 i = 0; i < cnt; ++i) {
                u8* e = t + i * 4;
                pl("fol", s32(k), id, reinterpret_cast<const CombatLink*>(e + u16(fld<be<u16>>(e, 0))));
            }
            if (kr && (id == 200 || id >= 800 || id == 80)) {   // TEMP s71: the move's events
                u8* et = mv + u16(fld<be<u16>>(mv, 0x0a));
                for (u32 i = 0; i < u32(mv[0x16]); ++i) {
                    u8* ee = et + i * 4;
                    const auto* ev = reinterpret_cast<const CombatEvent*>(ee + u16(fld<be<u16>>(ee, 0)));
                    std::fprintf(stderr, "s71evt %08x move %d i %u act %d cond %d flags %x win %u..%u param %d chance %d diff %d hash %08x\n",
                                 f, id, i, s32(ev->action), s32(ev->condition), u32(ev->flags), u32(u16(ev->start)),
                                 u32(u16(ev->end)), s32(s16(ev->param)), s32(ev->chance), s32(ev->difficulty), u32(ev->hash));
                }
            }
        }
    }
}

const CombatLink* combat_pick_link(CombatCtl* c, s32 kind, s32 x, s32 a, s32 b, s32 y, s32 who) {
    s70_dump_file(c);
    const CombatLink* list[64];
    const u32 state = combat_state_bits(c->creature);
    s32 best = 0x7fffffff;
    u32 n = 0;
    if (c->playing) {
        u8* move = c->move;
        const u32 count = move[0x14];
        if (count != 0) {
            collect_links(c, move + u16(fld<be<u16>>(move, 6)), count, kind, state, x, a, b, y, who, best, n, list);
            if (n > 0) return list[engine::rng_below(&engine::g_rng, n)];
        }
    }
    for (u32 k = 0; k < 8; ++k) {
        u8* set = ptr<u8>(u32(fld<be<u32>>(c->combat_file.get(), 0x44 + k * 4)));
        if (!set) continue;
        u8* data = ptr<u8>(u32(fld<be<u32>>(set, 8)));
        const u32 count = u16(fld<be<u16>>(data, 2));
        if (count == 0) continue;
        collect_links(c, data + u16(fld<be<u16>>(data, 4)) + 4, count, kind, state, x, a, b, y, who, best, n, list);
    }
    if (n == 0) return nullptr;
    return list[engine::rng_below(&engine::g_rng, n)];
}

// @gow1 000c9cf4  link l (with a time) onto the controller's ring (links to move -2 are not queued)
void combat_queue_link(CombatCtl* c, const CombatLink* l, f32 t) {
    if (s32(l->move) == -2) return;
    u8* slot = c->queue.get() + c->queue_tail * 8;
    fld<be<u32>>(slot, 0) = addr_of(l);
    fld<be<f32>>(slot, 4) = t;
    if (c->queue_head == 0xff) c->queue_head = c->queue_tail;
    c->queue_tail = u8((c->queue_tail + 1) & (c->queue_size - 1));
}

// ---- the moves of the combat file's link sets: per set, data +0 the count, +8.. 0x18-byte records sorted by
// their +4 id

namespace {

struct MoveTable {
    u32 count;
    u8* base;
};

// @gow1 000ca020
u16 move_table_id(const MoveTable* t, s32 i) { return fld<be<u16>>(t->base + i * 0x18, 4); }

// @gow1 000ca044  the record with `id` (the ids ascend: stops at a larger one)
u8* move_table_find(const MoveTable* t, u16 id) {
    const s32 n = s32(t->count);
    for (s32 i = 0; i < n;) {
        const s32 at = i++;
        const u16 v = move_table_id(t, at);
        if (id == v) return t->base + at * 0x18;
        if (id < v || i == n) break;
    }
    return nullptr;
}

}  // namespace

// @gow1 000ca100
u8* combat_move_find(u8* set, u32 id) {
    u8* data = ptr<u8>(u32(fld<be<u32>>(set, 8)));
    const MoveTable t{u16(fld<be<u16>>(data, 0)), data + 8};
    return move_table_find(&t, u16(id));
}

// @gow1 000ca144
u8* combat_move_by_id(u8* combat_file, s32 id) {
    for (u32 k = 0; k < 8; ++k) {
        u8* set = ptr<u8>(u32(fld<be<u32>>(combat_file, 0x44 + k * 4)));
        if (!set) continue;
        if (u8* m = combat_move_find(set, u32(id))) return m;
    }
    return nullptr;
}

// @gow1 000bbca8  the clip (group, else single animation) named `hash` in the stance's animation record
void stance_find_clip(u8* stance, u32 hash, ClipQuery* q) {
    u8* inst = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(stance, 0x88))), 4)));
    u8* model = ptr<u8>(u32(fld<be<u32>>(inst, 0xfc)));
    u8* record = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(model, 0x88))), 0x1c)));
    if (u8* g = engine::anim_record_find_group(record, hash)) {
        q->clip = s32(fld<be<u32>>(g, 4));
        q->count = fld<be<u32>>(g, 0xc);
        return;
    }
    const s32 a = engine::anim_record_find_anim(record, hash, 0);
    q->clip = a;
    q->count = a == -1 ? 0 : 1;
}

// @gow1 00011f98 @gow1 000132c8  the ring's nodes back to the AI pool
void clip_query_free(ClipQuery* q) {
    engine::ObjLink* head = &q->ring;
    for (engine::ObjLink* l = head->next.get(); l != head;) {
        engine::ObjLink* next = l->next.get();
        mem::pool_free(game::g_ai_instance_pool.get(), l);
        l = next;
    }
}

namespace {

// the flags word of clip `clip` in an animation set (groups at +0x18.., +0x12 how many; each group +0xc its
// clip count, +8 flags (0x20000: no entries), +0x30 the clips' offsets)
u32 clip_flags(u8* set, u32 clip) {
    const u32 groups = u16(fld<be<u16>>(set, 0x12));
    for (u32 g = 0; g < groups; ++g) {
        u8* grp = ptr<u8>(addr_of(set) + u32(fld<be<u32>>(set, 0x18 + g * 4)));   // (32-bit wrap)
        const u32 n = fld<be<u32>>(grp, 0xc);
        if (clip < n) {
            if (u32(fld<be<u32>>(grp, 8)) & 0x20000) break;
            return fld<be<u32>>(ptr<u8>(addr_of(grp) + u32(fld<be<u32>>(grp, 0x30 + clip * 4))), 0);
        }
        clip -= n;
    }
    return 0;   // NB the PS3 reads address 0 here
}

}  // namespace

// @gow1 000d1158  the link's move played: the controller stopped, the move's clip found in the creature's
// stance and played from the link's start (kind 0x12: in step with the tied creature's move), the
// controller's state reset for the move, ties made (move flags 0x20) and the move's first events run
void combat_play_link(CombatCtl* c, const CombatLink* l) {
    game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(c));
    if (u32(l->flags) & 0x800) c->flags = u32(c->flags) & ~0x400u;
    if (u32(l->flags) & 8) c->flags = u32(c->flags) & ~0x1000u;
    s32 id = l->move;
    if (id == -1) return;
    f32 t;
    u8* move;
    if (u8(l->kind) == 0x12) {
        Actor* tied = combat_tied_creature(c);
        if (!tied) return;
        CombatCtl* oc = vcall<CombatCtl*>(tied, 12);
        if (!oc->playing) return;
        id = oc->move_id;
        t = move_point(oc);
        move = combat_move_by_id(c->combat_file, id);
    } else {
        t = f32(u16(l->start_at)) / 65535.0f;
        move = combat_move_by_id(c->combat_file, id);
    }
    if (!move) return;
    Actor* cr = c->creature;
    // port debug aid: the moves the player and the Hydra heads (listener 251) play; GOWC_HITLOG=2: every creature
    static const char* const hitlog_env = std::getenv("GOWC_HITLOG");
    const s32 lid = (hitlog_env && cr->listener) ? s16(vcall<u32>(cr->listener.get(), 3)) : -1;
    if (hitlog_env && lid >= 250 && lid <= 253) s70_dump_file(c);   // TEMP s78: the Hydra heads' files too
    if (hitlog_env && (s32(u32(cr->state)) < 0 || (lid >= 250 && lid <= 253) || hitlog_env[0] == '2'))
        std::fprintf(stderr, "s42move f%u %s move %d kind %d hp %.0f 1b0 %d pos %.1f %.1f %.1f lid %d mf %x tgt %x tie %x\n", u32(render::g_video.frame),
                     s32(u32(cr->state)) < 0 ? "kratos" : lid == 251 ? "hydra" : "foe", id, s32(l->kind), f32(cr->_164), s32(c->_1b0),
                     cr->instance ? f32(cr->instance->local.m[12]) : 0.0f, cr->instance ? f32(cr->instance->local.m[13]) : 0.0f,
                     cr->instance ? f32(cr->instance->local.m[14]) : 0.0f, lid,
                     u32(u16(fld<be<u16>>(move, 0xe))), u32(c->target), u32(c->tie));
    if (hitlog_env && s32(u32(cr->state)) < 0) {   // TEMP s67: Kratos's target and the values his links test
        Actor* tg = combat_target(c);
        std::fprintf(stderr, "s67tgt f%u target %x tie %x obj %p lid %d param %d mode %d hp %d\n", u32(render::g_video.frame),
                     u32(c->target), u32(c->tie), static_cast<void*>(tg),
                     (tg && tg->listener) ? s32(s16(vcall<u32>(tg->listener.get(), 3))) : -1, combat_target_param(c),
                     combat_target_mode(c), combat_target_health(c));
        if (tg) {
            Vec4 p0, p1;
            void* const* vt = reinterpret_cast<bep<void* const>*>(tg)->get();
            reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[29])(&p0, tg, 0);
            reinterpret_cast<void (*)(Vec4*, void*, u32)>(vt[29])(&p1, tg, 1);
            std::fprintf(stderr, "s67aim aim0 %.1f %.1f %.1f aim1 %.1f %.1f %.1f\n", f32(p0.x), f32(p0.y), f32(p0.z),
                         f32(p1.x), f32(p1.y), f32(p1.z));
        }
    }
    u8* stance = vcall<u8*>(cr, 11);
    ClipQuery q;
    q._00 = 0;
    q.ring.next = &q.ring;
    q.ring.prev = &q.ring;
    q._18 = 0;
    stance_find_clip(stance, fld<be<u32>>(move, 0), &q);
    game::script_event_post(0x40b, u32(id), 0, 0, cr->instance);
    if (s32(q.clip) != -1) {
        c->clip = u32(s32(q.clip));
        u8* set = ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(stance, 0xa4))), 0x1c)));
        if (!(clip_flags(set, u32(c->clip)) & 0x108)) fld<be<u32>>(stance, 0xa8) = 1;
        const u16 hs = fld<be<u16>>(move, 0xc);
        const u32 bits = (u32(hs) << 16 & 0x80000000u) | (u32(hs) << 13 & 0x0fffe000u);
        const f32 speed = std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
        c->eval = game::stance_play_clip(speed, t, stance, c->clip);
        if (s32(u32(cr->state)) < 0) {
            game::player_move_used(&game::g_player_stats_state, s16(id));
            fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 0x50) = 0;
        }
        c->playing = l;
        c->fired = 0;
        c->_70 = u64(c->_70) | 0xffffffffull;
        c->move = move;
        c->_50 = frame_now();
        c->move_id = id;
        game::combat_ctl_clear_targets(reinterpret_cast<game::CombatCtl*>(c));
        const u16 mf = fld<be<u16>>(c->move.get(), 0xe);
        if (!(mf & 0x60)) {
            c->tie = 0;
        } else if (mf & 0x20) {
            // tie to the target: both controllers get a 0.1 blend when the tie is new, and the other one is
            // tied back to the first live object of this creature's instance list
            u32 h = c->tie;
            bool fresh = false;
            if (h == 0) {
                h = c->target;
                c->tie = h;
                fresh = true;
                if (c->playing && (u16(fld<be<u16>>(c->move.get(), 0xe)) & 8)) c->target = 0;
                else h = c->tie;
            }
            if (u8* e = handle_entry(h)) {
                if (Actor* other = ptr<Actor>(u32(fld<be<u32>>(e, 8)))) {
                    CombatCtl* oc = vcall<CombatCtl*>(other, 12);
                    if (fresh) {
                        c->_1bc = 0.1f;
                        oc->_1bc = 0.1f;
                    }
                    u32 first = 0;
                    auto* head = ptr<engine::ObjLink>(u32(fld<be<u32>>(cr->instance.get(), 0xf4)));
                    if (head) {
                        for (engine::ObjLink* n = head->next.get(); n != head; n = n->next.get()) {
                            const u32 v = fld<be<u32>>(n, 8);
                            if (!(v & 0xe0000000u)) {
                                first = v;
                                break;
                            }
                        }
                    }
                    oc->tie = first;
                }
            }
        }
        c->stamp = -1;
        if (c->playing && frame_now() != -1) {
            c->stamp = frame_now();
            combat_events_update(c);
        }
    }
    clip_query_free(&q);
}

// @gow1 000d16cc  the ring emptied, the last link in it played
void combat_play_queued(CombatCtl* c) {
    if (c->queue_head == 0xff) return;
    u32 l = 0;
    do {
        l = fld<be<u32>>(c->queue.get() + c->queue_head * 8, 0);
        c->queue_head = u8((c->queue_head + 1) & (c->queue_size - 1));
        if (c->queue_head == c->queue_tail) {
            c->queue_tail = 0;
            c->queue_head = 0xff;
        }
    } while (c->queue_head != 0xff);
    combat_play_link(c, ptr<const CombatLink>(l));
}

// @gow1 000d1758  a hit of `amount` on the controller's creature (kind bits: 1 no hit-reaction move, 2 skip the
// event update and the guards, 4 always let the creature take it). Returns the amount taken (0: not taken).
f32 combat_hit(CombatCtl* c, f32 amount, s32 a, s32 b, s32 who, Vec4 push, s32 mask, s32 kind) {
    if (!(kind & 2)) {
        if (c->playing && s32(c->stamp) != frame_now()) {
            c->stamp = frame_now();
            combat_events_update(c);
        }
        if ((u32(c->flags) & 2) || game::game_var0() != 0) return 0.0f;
    }
    Actor* cr = c->creature;
    if (f32(cr->_164) <= 0.0f) return 0.0f;
    if (s32(u32(cr->state)) < 0 && (player_flags() & 2)) {
        // a player-driven creature: the difficulty's damage scale
        const u32 d = g_0053aaa4[0x7d];
        amount = amount * f32(fld<be<f32>>(&game::g_player_stats_tweaks, 0x98 + d * 72));
    }
    bool taken = true;
    u32 reacted = 0;   // the creature's own reaction (slot 8)
    if (!(kind & 4) && (u32(mask) & u32(fld<be<u32>>(cr->instance.get(), 0xec)) & 3) != 0 &&
        (u32(c->flags) & 0x2000) == 0) {
        taken = false;
    } else {
        reacted = vcall<u32>(cr, 8, amount);
    }
    game::script_event_post(0x40f, u32(s64(amount)), u32(s64(f32(cr->_164))), 0, cr->instance);
    const CombatLink* next = nullptr;
    if (f32(cr->_164) <= 0.0f) next = combat_pick_link(c, 0xe, -1, a, b, -1, who);
    else if (reacted != 0) next = combat_pick_link(c, 0x15, -1, a, b, -1, who);
    else if (!(kind & 1)) next = combat_pick_link(c, 0xd, -1, a, b, -1, who);
    const f32 h = vcall<f32>(cr, 22);
    const f32 py = f32(push.y) / h * 16.0f;
    const f32 px = f32(push.x) / h * 16.0f;
    const f32 pz = f32(push.z) / h * 16.0f;
    vcall<void>(cr, 9, Vec4{px, py, pz, 0.0f});
    c->_34 = 0.0f;
    c->_2c = 1.0f;
    c->_30 = 1.0f;
    if (next) {
        c->queue_tail = 0;
        c->queue_head = 0xff;
        combat_queue_link(c, next, 0.0f);
        combat_play_queued(c);
    }
    return taken ? amount : 0.0f;
}

// ---- the creature AI state table's destructors (vtable 0x4d0e70, game/creature_ai.cpp: +0x08 one array of
// 0x1c-byte states per kind (+0x24 kinds, +0x20 states each), from the pool at +0x18)

// @gow1 00011f68 @gow2 00018624  the table's storage given back to the AI navigation pool
void creature_ai_table_free(void* t) { mem::pool_free(game::g_creature_ai_pool.get(), t); }

// @gow1 000120fc @gow1 000121f4  every kind's states released (their clip queries) and the arrays given back to the pool.
// The PS3 first writes the table's own vtable 0x4d0e70 (A's k_creature_ai_vt), which the object already has.
void creature_ai_table_destruct(u8* t) {
    auto w = [&](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(t + off); };
    for (s32 k = 0; k < s32(u32(w(0x24))); ++k) {
        u8* states = ptr<u8>(u32(w(8 + k * 4)));
        if (!states) continue;
        for (s32 i = 0; i < s32(u32(w(0x20))); ++i) clip_query_free(reinterpret_cast<ClipQuery*>(states + i * 0x1c));
        mem::pool_free(ptr<mem::Pool>(u32(w(0x18))), states);
        w(8 + k * 4) = 0;
    }
}

// @gow1 00012000  ... and the table freed
void creature_ai_table_delete(u8* t) {
    creature_ai_table_destruct(t);
    creature_ai_table_free(t);
}

// PC (issue #6): a follow-up link ending its window at E is taken on the frame whose time t is still inside the
// window (t <= E) while the move's forecast point (t + this frame's step) has reached E. On the PS3 every
// frame's step was the same 1/60 s, so a frame's t was exactly the last frame's forecast and one frame always
// held both. With an unlocked frame rate each frame's step is its own length: a frame longer than the one
// before lands t past last frame's forecast, and an E in that gap was never taken: the move played out with
// nothing queued (the cabin minigame stopped on the vase; issue #6). The windows are therefore tested at t
// capped at last frame's forecast for the same move: the point a fixed step would have reached. At a steady
// 60 FPS t equals the forecast and nothing changes.
// (Kept here, not in combat_frame.cpp, because GOW2 builds this file too: nothing sets it there, so GOW2's
// windows are tested at t as before.)
namespace {
struct Seen {
    const CombatCtl* ctl = nullptr;
    u32 move = 0, eval = 0;
    f32 point = 0.0f;
};
Seen g_seen;   // the controller combat_frame is running for (none outside it)
}  // namespace

void combat_seen_set(const CombatCtl* c, u32 move, u32 eval, f32 point) { g_seen = Seen{c, move, eval, point}; }

f32 combat_seen_point(CombatCtl* c, f32 t) {
    const Seen& f = g_seen;
    if (f.ctl != c || f.move != addr_of(c->move.get()) || f.eval != addr_of(c->eval.get())) return t;
    return t > f.point ? f.point : t;
}

}  // namespace gowc::foe

