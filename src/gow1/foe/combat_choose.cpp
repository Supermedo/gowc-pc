// SuperMedo God of War Collection PC - decompiled GOW1: a creature's combat controller choosing its next move
// (the "CombatFile" unit 0xca234-0xd906c, layout in foe/combat_ctl.h). While a move plays, its
// follow-up links whose window holds the move's point are ranked (1: a plain one, 2: a combo held from an
// earlier frame, 3: the rest, 4: flagged 0x1000) and one of the best is queued, unless what is queued already
// ranks higher. Without a move, the links of the combat file's eight sets that match get a score and one of
// the lowest-scored is queued. A link can also need a pad input (its kind's button pressed / released / held,
// a stick direction relative to the creature, the player's speed), a magic the player could cast, and more.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/foe/combat_ctl.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/magic/magic.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                 // the object handle table
extern gowc::be<gowc::u32> g_player_obj;           // the player object (player.cpp): +8 its input
extern gowc::be<gowc::u32> g_hero_cam;             // the hero camera (hero_camera.cpp): +2 its mode
extern gowc::u8 g_0053aaa4[];                      // the player's state (+0x7e: the magic, +0x82: unlocks)
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);           // 0x1af2f0 level_sets.cpp
}

namespace gowc::foe {
void s70_dump_file(CombatCtl* c);   // TEMP s71 combat_moves.cpp

using engine::Actor;
using engine::vcall;

// the frame the "magic out" sound last played (one a frame)
be<s32> g_magic_out_frame = 0;   // @gow1 00560a2c

// a link kind's pad button (bit of the pad's +0x28 / +0x2c words), -1: the kind has its own test
const s8 k_link_kind_button[0x18] = {   // @gow1 00474680
    -1, 6, 7, 4, 5, 2, 0, 9, 3, 1, 10, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0,
};

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

s32 frame_now() { return s32(render::g_video.frame); }

u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<u8>(u32(fld<be<u32>>(e, 8)));
}

// the button table read as the PS3 does (kinds 0x18..0x7f and negative ones read past it into other data in
// the original; the combat files only use 0..0x16)
s32 kind_button(s8 kind) {
    if (kind < 0 || kind >= s8(sizeof(k_link_kind_button))) return -1;
    return k_link_kind_button[kind];
}

// minus the dot product of an instance row with a stick direction (as the PS3 rounds it)
f32 row_dot(const be<f32>* row, f32 sx, f32 sy, f32 sz) {
    const f32 a = f32(row[0]) * sx;
    const f32 b = std::fmaf(-f32(row[1]), sy, -a);
    return std::fmaf(-f32(row[2]), sz, b);
}

// a queued / candidate link's rank (see the top of the file); `combo` is the bit test for a combo (_1d 3)
s32 link_rank(const CombatLink* l, s32 combo) {
    s32 r = 1;
    if (l->kind != 0xb) r = l->_1d == 3 ? combo : 3;
    if ((u32(l->flags) & 0x1000) && r != -1) r = 4;
    return r;
}

}  // namespace

// @gow1 000c9ae8  the creature the controller is after: in a tied move (+0xe & 0x60) the tie when there is one,
// else the target (null when the handle is stale)
Actor* combat_target(CombatCtl* c) {
    u32 h = c->target;
    if (c->playing && (u16(fld<be<u16>>(c->move.get(), 0xe)) & 0x60) && u32(c->tie)) h = c->tie;
    return reinterpret_cast<Actor*>(handle_obj(h));
}

// @gow1 000c9b78  the target's controller +0x1b0 (event 20's param), -2 without a target or controller
s32 combat_target_param(CombatCtl* c) {
    Actor* t = combat_target(c);
    if (!t) return -2;
    if (!vcall<CombatCtl*>(t, 12)) return -2;
    return vcall<CombatCtl*>(t, 12)->_1b0;
}

// @gow1 000c9c1c  the target's +0x164 as an integer, -1 without one
s32 combat_target_health(CombatCtl* c) {
    Actor* t = combat_target(c);
    if (!t) return -1;
    return s32(f32(t->_164));
}

// @gow1 000cba10  the target's listener mode (slot 3), -2 without a target or controller
s32 combat_target_mode(CombatCtl* c) {
    Actor* t = combat_target(c);
    if (!t) return -2;
    if (!vcall<CombatCtl*>(t, 12)) return -2;
    return s16(vcall<u32>(t->listener.get(), 3));
}

// @gow1 000cbaa8  the pad and game conditions of link l: its kind's button test (_1d: 1 pressed, 2 released,
// 3/4 held, 5 not held) or the kind's own test, the magic it needs (_1f: 7 an unlock bit, else the selected
// magic must match and be castable; a refused kind 6 plays "SND_IG_MAGICOUT" once a frame), then the stick /
// speed test (_1e: 1 slow, 2 full, 3/4 along/against the creature's row 0, 5/6 its row 2, 7/8/15 the player's
// speed above 2/4/15; 9..14 the same on the right stick, only with the hero camera in mode 1). pad: the pad
// state when the player drives the creature (0: none)
u32 combat_link_allowed(CombatCtl* c, const CombatLink* l, u8* pad) {
    u8* pl = ptr<u8>(u32(g_player_obj));
    if (!pl) return 0;
    const s32 btn = kind_button(l->kind);
    if (btn == -1) {
        switch (u8(l->kind)) {
        case 0:
        case 13:
        case 14:
        case 15:
        case 16:
        case 21:
            return 0;
        case 12: {
            if (!pad) return 0;
            if ((u32(fld<be<u32>>(pad, 0x28)) & ~u32(fld<be<u32>>(pad, 0x2c))) & 0xff) break;
            u8* in = ptr<u8>(u32(fld<be<u32>>(pl, 8)));
            if (f32(fld<be<f32>>(in, 0xdc)) > 0.5f) break;
            if (f32(fld<be<f32>>(in, 0xec)) > 0.5f) break;
            return 0;
        }
        case 17:
            if (l->_1d == 4) {
                if (c->_9d) break;
                return 0;
            }
            if (s32(c->_a4) + 1 != frame_now()) return 0;
            break;
        case 18:
            if (Actor* t = combat_tied_creature(c)) {
                CombatCtl* tc = vcall<CombatCtl*>(t, 12);
                if (tc->playing && c->playing && s32(c->move_id) == s32(tc->move_id) &&
                    s32(c->_50) - s32(tc->_50) >= 0)
                    return 0;
            }
            break;
        case 19: {
            if (!pad) return 0;
            u8* in = ptr<u8>(u32(fld<be<u32>>(pl, 8)));
            if (f32(fld<be<f32>>(in, 0xdc)) > 0.5f) break;
            if (f32(fld<be<f32>>(in, 0xec)) > 0.5f) break;
            return 0;
        }
        case 20: {
            Actor* cr = c->creature;
            u8* r = vcall<u8*>(cr, 10);
            if (!(u32(fld<be<u32>>(r, 0x30)) & 1)) return 0;
            if (u32(fld<be<u32>>(cr, 0x2c0)) & 8) return 0;
            break;
        }
        case 22:
            if (s32(c->_a8) + 1 != frame_now()) return 0;
            break;
        default:
            break;
        }
    } else {
        const u8 how = l->_1d;
        if (how <= 5) {
            const u32 bit = 1u << btn;
            u32 hit = 1;
            switch (how) {
            case 1:
                if (!pad) return 0;
                hit = u32(fld<be<u32>>(pad, 0x28)) & ~u32(fld<be<u32>>(pad, 0x2c)) & bit;
                break;
            case 2: {
                if (!pad) return 0;
                const u32 now = fld<be<u32>>(pad, 0x28);
                hit = (now ^ u32(fld<be<u32>>(pad, 0x2c))) & ~now & bit;
                break;
            }
            case 3:
            case 4:
                if (!pad) return 0;
                hit = bit & u32(fld<be<u32>>(pad, 0x28));
                break;
            case 5:
                if (!pad) return 0;
                hit = bit & ~u32(fld<be<u32>>(pad, 0x28));
                break;
            default:
                break;
            }
            if (!hit) return 0;
        }
    }

    const s8 need = s8(l->_1e[1]);
    if (need != 0) {
        if (need == 7) {
            if (!((s32(u16(fld<be<u16>>(g_0053aaa4, 0x82))) >> (need - 1)) & 1)) return 0;
        } else {
            if (s32(need) != s32(g_0053aaa4[0x7e])) return 0;
            be<u32> ready;
            if (!magic::magic_ready(pl, &ready)) {
                if (u8(l->kind) != 6) return 0;
                if (!pad) return 0;
                if (!((u32(fld<be<u32>>(pad, 0x28)) & ~u32(fld<be<u32>>(pad, 0x2c))) & 1)) return 0;
                if (frame_now() == s32(g_magic_out_frame)) return 0;
                g_magic_out_frame = frame_now();
                engine::ObjClass* cls = g_006cffd0[1];
                Actor* cr = c->creature;
                auto* lvl = static_cast<u8*>(cls->vt->slot_50(cls, reinterpret_cast<engine::ObjHdr*>(cr->instance.get())));
                const u32 s = engine::level_find(ptr<u8>(u32(fld<be<u32>>(lvl, 0x88))), "SND_IG_MAGICOUT");
                if (!s) return 0;
                engine::c26_obj_play(reinterpret_cast<engine::C26Obj*>(c->creature->body.get()), s);
                return 0;
            }
        }
    }

    s32 dir = s8(l->_1e[0]);
    u8* in = ptr<u8>(u32(fld<be<u32>>(pl, 8)));
    f32 sx, sy, sz, mag;
    if (u16(dir - 9) <= 5) {
        dir -= 8;
        sx = fld<be<f32>>(in, 0xe0);
        sy = fld<be<f32>>(in, 0xe4);
        sz = fld<be<f32>>(in, 0xe8);
        mag = fld<be<f32>>(in, 0xec);
        if (u16(fld<be<u16>>(ptr<u8>(u32(g_hero_cam)), 2)) != 1) return 0;
    } else {
        sx = fld<be<f32>>(in, 0xd0);
        sy = fld<be<f32>>(in, 0xd4);
        sz = fld<be<f32>>(in, 0xd8);
        mag = fld<be<f32>>(in, 0xdc);
    }
    f32 speed = fld<be<f32>>(pl, 0x50);
    if (!pad) {
        speed = 0.0f;
        mag = 0.0f;
    }
    if (u16(dir) > 15) return 0;
    const be<f32>* rows = c->creature->instance->local.m;
    switch (dir) {
    case 0:
        return 1;
    case 1:
        return mag < 0.8f ? 1 : 0;
    case 2:
        return mag >= 0.8f ? 1 : 0;
    case 3:
        if (!(mag > 0.8f)) return 0;
        return row_dot(rows, sx, sy, sz) >= 0.707f ? 1 : 0;
    case 4:
        if (!(mag > 0.8f)) return 0;
        return row_dot(rows, sx, sy, sz) <= -0.707f ? 1 : 0;
    case 5:
        if (!(mag > 0.8f)) return 0;
        return row_dot(rows + 8, sx, sy, sz) >= 0.707f ? 1 : 0;
    case 6:
        if (!(mag > 0.8f)) return 0;
        return row_dot(rows + 8, sx, sy, sz) <= -0.707f ? 1 : 0;
    case 7:
        return speed > 2.0f ? 1 : 0;
    case 8:
        return speed > 4.0f ? 1 : 0;
    case 15:
        return speed > 15.0f ? 1 : 0;
    default:
        return 0;
    }
}

// @gow1 000cc1b0  the next move picked and queued (see the top of the file). point: the playing move's point
// after this frame. pad is ignored while the game var 0 is set. A creature at +0x164 <= 0 with nothing queued
// gets its kind 14 link (its death)
void combat_choose(f32 point, CombatCtl* c, u32 pad) {
    if (game::game_var0() != 0) pad = 0;
    if (!c->combat_file) return;
    if (!vcall<u32>(c->creature.get(), 20)) return;
    const u32 state = combat_state_bits(c->creature);
    const s32 a = combat_target_param(c);
    const s32 b = combat_target_mode(c);
    const s32 y = combat_target_health(c);
    const CombatLink* cand[35];
    if (s32(u32(c->creature->state)) < 0) s70_dump_file(c);   // TEMP s71
    {   // TEMP s71 debug aid (GOWC_S71_KEY=<key>): R3 on Kratos plays that key of his combat file (combat_ctl_set_move)
        static const char* const key = std::getenv("GOWC_S71_KEY");
        // TEMP s79 debug aid (GOWC_S79_HEADKEY=<key>): R3 makes the main Hydra head (listener 250) play that key
        static const char* const hkey = std::getenv("GOWC_S79_HEADKEY");
        static bool hk_armed = false;
        if (hkey && pad && s32(u32(c->creature->state)) < 0 &&
            (u32(fld<be<u32>>(ptr<u8>(pad), 0x28)) & ~u32(fld<be<u32>>(ptr<u8>(pad), 0x2c)) & 0x400)) {
            hk_armed = true;
            return;
        }
        if (hkey && hk_armed && c->creature->listener && s16(vcall<u32>(c->creature->listener.get(), 3)) == 250) {
            hk_armed = false;
            game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(c), s16(std::atoi(hkey)));
            return;
        }
        if (key && pad && s32(u32(c->creature->state)) < 0 &&
            (u32(fld<be<u32>>(ptr<u8>(pad), 0x28)) & ~u32(fld<be<u32>>(ptr<u8>(pad), 0x2c)) & 0x400)) {
            game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(c), s16(std::atoi(key)));
            return;
        }
    }
    {   // TEMP s67: Kratos's link inputs on any new press
        static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
        const u32 nw = pad ? u32(fld<be<u32>>(ptr<u8>(pad), 0x28)) & ~u32(fld<be<u32>>(ptr<u8>(pad), 0x2c)) : 0;
        if (lg && nw && s32(u32(c->creature->state)) < 0) {
            Actor* tg = combat_target(c);
            std::fprintf(stderr, "s67press f%u new %x playing %d move %d target %x a %d b %d y %d circle %x state %x\n",
                         u32(render::g_video.frame), nw, c->playing ? 1 : 0, s32(c->move_id), u32(c->target), a, b, y,
                         tg ? u32(fld<be<u32>>(tg, 0x1a4)) : 0xdeadu, state);
        }
    }

    if (c->playing) {
        // the playing move's follow-ups
        u8* move = c->move;
        const u32 n = move[0x14];
        u8* table = move + u16(fld<be<u16>>(move, 6));
        s32 count = 0, best = 0;
        for (u32 i = 0; i < n; i++) {
            u8* e = table + i * 4;
            const auto* l = reinterpret_cast<const CombatLink*>(e + u16(fld<be<u16>>(e, 0)));
            u8* ev = c->eval;
            f32 len = 0.0f;
            if (u8* clip = fld<bep<u8>>(ev, 0x3c).get()) len = fld<be<f32>>(clip, 0x1c);
            f32 t = f32(fld<be<f32>>(ev, 0xc)) / len;
            if (!(t > 0.0f)) t = 0.0f;
            else if (!(t < 1.0f)) t = 1.0f;
            t = combat_seen_point(c, t);   // PC: the point a fixed step would see (issue #6)
            if (!(f32(u16(l->start)) / 65535.0f <= t)) continue;
            if (!(f32(u16(l->end)) / 65535.0f >= t)) continue;
            {   // TEMP s80: Kratos's follow-up links of move 800 / 204 each frame (window, time, clip length)
                static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
                if (lg && s32(u32(c->creature->state)) < 0 && (s32(c->move_id) == 800 || s32(c->move_id) == 204))
                    std::fprintf(stderr, "s80lnk f%u m%d i%u lmove %d kind %d 1d %u win %u..%u flags %x tm %.4f len %.4f t %.4f pt %.4f q %u allow %u match %u b %d\n",
                                 u32(render::g_video.frame), s32(c->move_id), i, s32(l->move), s32(l->kind), u32(l->_1d),
                                 u32(l->start), u32(l->end), u32(l->flags), f32(fld<be<f32>>(ev, 0xc)), len, t, point,
                                 u32(c->queue_head), combat_link_allowed(c, l, ptr<u8>(pad)),
                                 combat_link_matches(c, l, nullptr, -1, state, -1, a, b, y, -1), b);
            }
            const s32 shift = s16(fld<be<s16>>(e, 2)) & 0x7f;
            const u64 bit = shift < 64 ? (u64(1) << shift) : 0;
            if (combat_link_allowed(c, l, ptr<u8>(pad)) &&
                combat_link_matches(c, l, nullptr, -1, state, -1, a, b, y, -1)) {
                const s32 r = link_rank(l, (bit & u64(c->_70)) != 0 ? 2 : -1);
                if (r > best) {
                    best = r;
                    count = 1;
                    cand[0] = l;
                } else if (r == best) {
                    cand[count++] = l;
                }
                continue;
            }
            c->_70 = u64(c->_70) & ~bit;
        }
        if (c->queue_head != 0xff) {
            const auto* q = ptr<const CombatLink>(u32(fld<be<u32>>(c->queue.get(), c->queue_head * 8)));
            if (link_rank(q, 2) > best) return;
        }
        if (count <= 0) return;
        const CombatLink* l = cand[engine::rng_below(&engine::g_rng, u32(count))];
        c->queue_tail = 0;
        c->queue_head = 0xff;
        if (u32(l->flags) & 1) {
            combat_queue_link(c, l, 0.0f);
            return;
        }
        const f32 at = f32(u16(l->end)) / 65535.0f;
        if (!(at <= point) && (l->kind == 0xb || l->_1d == 3)) return;
        combat_queue_link(c, l, at);
        return;
    }

    // no move: the combat file's eight link sets, when the player drives the creature
    if (pad) {
        s32 best = 0x7fffffff, count = 0;
        for (u32 set = 0; set < 8; set++) {
            u8* s = fld<bep<u8>>(c->combat_file.get(), 0x44 + set * 4).get();
            if (!s) continue;
            u8* d = fld<bep<u8>>(s, 8).get();
            const u32 n = u16(fld<be<u16>>(d, 2));
            u8* table = d + u16(fld<be<u16>>(d, 4)) + 4;
            for (u32 i = 0; i < n; i++) {
                u8* e = table + i * 4;
                const auto* l = reinterpret_cast<const CombatLink*>(e + u16(fld<be<u16>>(e, 0)));
                if (std::getenv("GOWC_HITLOG") && s32(l->a) >= 820 && s32(l->a) <= 840 && a >= 820 && a <= 840)   // TEMP s68
                    std::fprintf(stderr, "s68allow f%u set %u move %d la %d lb %d kind %d 1d %u 1e %d need %d allowed %u flags %x a %d b %d\n",
                                 u32(render::g_video.frame), set, s32(l->move), s32(l->a), s32(l->b), s32(l->kind), u32(l->_1d),
                                 s32(s8(l->_1e[0])), s32(s8(l->_1e[1])), combat_link_allowed(c, l, ptr<u8>(pad)), u32(l->flags), a, b);
                if (!combat_link_allowed(c, l, ptr<u8>(pad))) continue;
                u32 score;
                if (!combat_link_matches(c, l, &score, -1, state, -1, a, b, y, -1)) continue;
                if (best > s32(score)) {
                    best = s32(score);
                    count = 1;
                    cand[0] = l;
                } else if (best == s32(score)) {
                    cand[count++] = l;
                }
            }
        }
        if (count > 0) {
            const u32 k = engine::rng_below(&engine::g_rng, u32(count));
            c->_64 = 0.0f;
            combat_queue_link(c, cand[k], 1.0f);
        }
    }
    if (f32(c->creature->_164) <= 0.0f && c->queue_head == 0xff) {
        if (const CombatLink* l = combat_pick_link(c, 0xe, -1, -1, -1, -1, -1)) combat_queue_link(c, l, 0.0f);
    }
}

// @gow1 000c9c30  the creature's health (+0x164) truncated to an int. NB for no creature the PS3 returns
// whatever r0 held; 0 here. No callers.
s32 creature_health_int(const u8* cr) {
    if (!cr) return 0;
    return s32(f32(*reinterpret_cast<const be<f32>*>(cr + 0x164)));
}

}  // namespace gowc::foe
